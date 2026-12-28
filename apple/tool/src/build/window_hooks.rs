//! Multi-window (`ExactApp` / `WindowHost`) and adaptive split (`SplitHost`) Swift hook
//! generation for `Links.swift` (`LLP 1212.003` D2, `P9`).
use super::{swift, SwiftSource};
use crate::build::SwiftFiles;
use crate::selection;
use exact_core_plan::{AdmissionHost, BindingKey};
use std::fmt::Write;
use std::path::PathBuf;

/// Extracts `(route_one_based, width, min_pane, max_pane)` entries for `Links.swift`.
pub(super) fn route_split_specs(plan: &exact_plan::Plan) -> Vec<(u32, u32, u32, u32)> {
    plan.route_splits
        .iter()
        .map(|s| (s.route.0 + 1, s.width, s.min_pane, s.max_pane))
        .collect()
}

/// Extracts `(route_one_based, detent_words)` entries for modal routes declaring `detents="..."`
/// (`LLP 1212` D3, P9/P18: build-generated per-route sheet detents table, zero bytes when unused).
pub(super) fn route_detent_specs(plan: &exact_plan::Plan) -> Vec<(u32, Vec<String>)> {
    plan.routes
        .iter()
        .enumerate()
        .filter_map(|(idx, route)| {
            let words: Vec<_> = plan.sheet_stops(route).map(str::to_owned).collect();
            (!words.is_empty()).then_some((idx as u32 + 1, words))
        })
        .collect()
}

/// The settings that `Links.swift` holds by route or page number, one a line. An update cannot
/// change them, so `delivery.json` names their digest.
pub(crate) fn numbered_settings(plan: &exact_plan::Plan) -> String {
    let mut out = String::new();
    for split in route_split_specs(plan) {
        let _ = writeln!(out, "split {split:?}");
    }
    for stops in route_detent_specs(plan) {
        let _ = writeln!(out, "stops {stops:?}");
    }
    for stops in exact_core_plan::native_tables::page_stops(plan) {
        let _ = writeln!(out, "page {stops:?}");
    }
    // A build without the attribute has no code that changes the stops of an open sheet.
    if exact_core_plan::native_tables::limits_sheet_stops(plan) {
        out.push_str("limits\n");
    }
    for (route, form, width) in plan.sheet_sizes() {
        let _ = writeln!(out, "size {:?}", (route.0 + 1, form, width));
    }
    for row in &plan.route_sheet_placements {
        let _ = writeln!(
            out,
            "placement {} {}",
            row.route.0 + 1,
            plan.str(row.placement)
        );
    }
    for (row, undimmed) in sheet_options(plan) {
        let preferences = (row.edge_attached, row.scroll_expands(), row.width_follows());
        let _ = writeln!(
            out,
            "options {:?}",
            (row.route.0 + 1, preferences, undimmed)
        );
    }
    out
}

use exact_schema::detents::{route_order, Detent};

fn identifier(stop: Detent, scope: &str, key: u32, declared: usize) -> String {
    let unit = match stop {
        Detent::Medium => return ".medium".into(),
        Detent::Large => return ".large".into(),
        Detent::Fit => "fit",
        Detent::Percent(_) => "pct",
        Detent::Points(_) => "pt",
    };
    format!(".init(\"exact.{scope}.{key}.{unit}.{declared}\")")
}

fn swift_detent(stop: Detent, scope: &str, key: u32, declared: usize) -> String {
    let id = identifier(stop, scope, key, declared);
    let height = match stop {
        Detent::Medium | Detent::Large => return format!("{id}()"),
        Detent::Fit => return format!("fittedRouteDetent(self, visit, {id})"),
        Detent::Percent(v) => format!("max(1, ctx.maximumDetentValue * CGFloat({:e}))", v / 100.0),
        Detent::Points(v) => format!("min(max(1, CGFloat({v:e})), ctx.maximumDetentValue)"),
    };
    format!(".custom(identifier: {id}) {{ ctx in {height} }}")
}

/// Emit module-scope `routeInitialDetent` hook when any route's first declared detent
/// is not its shortest ascending UIKit detent (`P9`: omitted when unused).
pub(super) fn emit_initial_detent_hook(
    out: &mut String,
    window_host: bool,
    route_detents: &[(u32, Vec<String>)],
) {
    return_if!(!window_host);
    let mut cases = String::new();
    for (route, words) in route_detents {
        let stops = route_order(words);
        if let Some(&(i, stop)) = stops.iter().min_by_key(|(i, _)| *i) {
            if stops[0].0 != i {
                let initial = identifier(stop, "route", *route, i);
                let _ = writeln!(cases, "  case {route}: return {initial}");
            }
        }
    }
    return_if!(cases.is_empty());
    out.push_str(
        "@MainActor func routeInitialDetent(_ view: SessionView, _ route: UInt32) -> UISheetPresentationController.Detent.Identifier? {\n  switch route {\n",
    );
    out.push_str(&cases);
    out.push_str("  default: return nil\n  }\n}\n");
}

pub(super) fn emit_sheet_options(out: &mut String, hooks: &super::SwiftHooks) {
    if hooks.live_routes()
        || hooks.window_host && hooks.route_sheet_sizes.iter().any(|s| s.2.is_some())
    {
        out.push_str(
            r#"@MainActor func updateFormSheetHeights(_ view: SessionView) {
  let height = view.bounds.height
  guard height > 0 else { return }
  for nav in view.modals.navigation.values where nav.modalPresentationStyle == .formSheet {
    let size = nav.preferredContentSize
    if size.width > 0 && size.height != height {
      nav.preferredContentSize.height = height
    }
  }
}
"#,
        );
    }
    let shared_ids = hooks.sheet_stops || hooks.report_stop;
    if (hooks.selected_stop || shared_ids) && !hooks.live_routes() {
        swift_sources! { out;
            shared_ids => ["@MainActor private func sheetStopIds(_ view: SessionView, _ root: ExactSceneEntry) -> [UISheetPresentationController.Detent.Identifier]? {\n"]
            else r#"@MainActor func requestedSheetStop(_ view: SessionView, _ root: ExactSceneEntry) -> UISheetPresentationController.Detent.Identifier? {
  guard let row: ExactSceneChrome = view.snapshot?.row(root.node, .chrome), row.selected_detent > 0 else { return nil }
"#;
        }
        out.push_str(
            r#"  let ids: [UISheetPresentationController.Detent.Identifier]
  switch root.route {
"#,
        );
        let ids = |out: &mut String, scope: &str, specs: &[(u32, Vec<String>)]| {
            for (key, words) in specs {
                let Some(ids) = words
                    .iter()
                    .enumerate()
                    .map(|(i, w)| Some(identifier(Detent::parse(w)?, scope, *key, i)))
                    .collect::<Option<Vec<_>>>()
                else {
                    continue;
                };
                let _ = writeln!(out, "  case {key}: ids = [{}]", ids.join(", "));
            }
        };
        ids(out, "route", &hooks.route_detents);
        if !hooks.page_detents.is_empty() {
            out.push_str(
                r#"  default:
    guard let page: ExactSceneSite = view.snapshot?.row(root.node, .site) else { return nil }
    switch page.site {
"#,
            );
            ids(out, "page", &hooks.page_detents);
            out.push_str("    default: return nil\n    }\n");
        } else {
            out.push_str("  default: return nil\n");
        }
        out.push_str("  }\n");
        out.when(shared_ids, "  return ids\n}\n");
        if hooks.selected_stop {
            if shared_ids {
                out.push_str(r#"@MainActor func requestedSheetStop(_ view: SessionView, _ root: ExactSceneEntry) -> UISheetPresentationController.Detent.Identifier? {
  guard let row: ExactSceneChrome = view.snapshot?.row(root.node, .chrome), row.selected_detent > 0,
"#);
                out.when(hooks.sheet_stops, "    row.sheet_stops == 0 || row.sheet_stops & (1 << (row.selected_detent - 1)) != 0,\n");
                out.push_str("    let ids = sheetStopIds(view, root) else { return nil }\n");
            }
            out.push_str(
                r#"  let index = Int(row.selected_detent) - 1
  return ids.indices.contains(index) ? ids[index] : nil
}
"#,
            );
        }
    }
    if hooks.report_stop {
        out.push_str(
            r#"private final class ReportedStop {
  let visit: UInt64
  let generation: UInt32
  let index: Int
  init(_ visit: UInt64, _ generation: UInt32, _ index: Int) {
    self.visit = visit
    self.generation = generation
    self.index = index
  }
}

@MainActor func reportSelectedStop(
  _ view: SessionView, _ root: ExactSceneEntry, _ sheet: UISheetPresentationController
) {
  guard view.routeDetents[root.route] == nil,
    let id = sheet.selectedDetentIdentifier ?? sheet.detents.first?.identifier,
    let snapshot = view.snapshot, let node = snapshot.node(root.node),
    node.flags & SceneFlag.disabled == 0, !snapshot.inert(root.node),
    let target = snapshot.nativeTarget(root.node),
    let index = "#,
        );
        out.push_str(if hooks.live_routes() {
            "loadedRoutes(view)?.stops(view, root.route, root.visit)?.first(where: { $0.id == id })?.declared"
        } else {
            "sheetStopIds(view, root)?.firstIndex(of: id)"
        });
        out.push_str(r#" else { return }
  let key = unsafeBitCast(ReportedStop.self, to: UnsafeRawPointer.self)
  let generation = target.target.generation
  if let old = objc_getAssociatedObject(sheet, key) as? ReportedStop,
    old.visit == root.visit, old.generation == generation, old.index == index { return }
  guard view.postNativeInput(target, .detentchange, request: root.visit, value: String(index)) else { return }
  objc_setAssociatedObject(sheet, key, ReportedStop(root.visit, generation, index), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  view.runPosted(shown: true, activation: false)
}
"#);
    }
    if hooks.selected_stop || hooks.route_grabber || hooks.sheet_stops {
        let [field, changed, value] = if hooks.sheet_stops {
            [
                ", offered: Bool",
                "\n    let offered = old.sheet_stops != row.sheet_stops",
                ", offered",
            ]
        } else {
            [""; 3]
        };
        let either = swift(hooks.sheet_stops, " || offered", "");
        let _ = write!(
            out,
            r#"@MainActor func pendingSheetStops(_ view: SessionView, _ revision: Revision) -> ((SessionView) -> Void)? {{
  guard !revision.chrome.isEmpty, !view.modals.navigation.isEmpty else {{ return nil }}
  let changes = revision.chrome.compactMap {{ row -> (node: UInt32, stop: Bool, grabber: Bool{field})? in
    guard let old: ExactSceneChrome = view.snapshot?.row(row.node, .chrome) else {{ return nil }}
    let stop = row.selected_detent != 0 &&
      (old.selected_detent != row.selected_detent || old.detent_request != row.detent_request)
    let grabber = old.sheet_grabber != row.sheet_grabber{changed}
    return stop || grabber{either} ? (row.node, stop, grabber{value}) : nil
  }}
  guard !changes.isEmpty else {{ return nil }}
  return {{ view in
    for item in view.modalEntryGroups() {{
      guard let root = item.entries.first, let change = changes.first(where: {{ $0.node == root.node }}),
        view.routeDetents[root.route] == nil, let nav = view.modals.navigation[item.group],
        !nav.isBeingDismissed, let sheet = nav.sheetPresentationController else {{ continue }}
"#
        );
        swift_sources! { out;
            hooks.route_grabber => ["      if change.grabber { applyRouteGrabber(view, root, sheet, initial: false) }\n"];
            hooks.sheet_stops => [
                r#"      if change.offered {
        sheet.animateChanges {
          routeSheetOptions(view, root, sheet)
"#,
                swift(
                    hooks.selected_stop,
                    "          if change.stop, let id = requestedSheetStop(view, root) { sheet.selectedDetentIdentifier = id }\n",
                    "",
                ),
                r#"        }
        view.scheduleModalBoundsSync()
        continue
      }
"#];
            hooks.selected_stop => [r#"      if change.stop, let id = requestedSheetStop(view, root), id != sheet.selectedDetentIdentifier {
        sheet.animateChanges { sheet.selectedDetentIdentifier = id }
        view.scheduleModalBoundsSync()
      }
"#];
        }
        out.push_str("    }\n  }\n}\n");
    }
    return_if!(
        !hooks.window_host
            || (hooks.sheet_options.is_empty()
                && hooks.sheet_placements.is_empty()
                && !hooks.route_grabber
                && !hooks.sheet_stops)
    );
    out.when(
        hooks.sheet_stops,
        include_str!("../../../sheet-stops/SheetStops.swift"),
    );
    if hooks.route_grabber {
        out.push_str(r#"@MainActor private func applyRouteGrabber(
  _ view: SessionView, _ root: ExactSceneEntry, _ sheet: UISheetPresentationController, initial: Bool
) {
  guard let row: ExactSceneChrome = view.snapshot?.row(root.node, .chrome),
    !initial || row.sheet_grabber != 0 else { return }
  let visible = row.sheet_grabber == 1 || (row.sheet_grabber == 0 && sheet.detents.count > 1)
  if sheet.prefersGrabberVisible != visible { sheet.prefersGrabberVisible = visible }
}
"#);
    }
    out.push_str("@MainActor func routeSheetOptions(_ view: SessionView, _ root: ExactSceneEntry, _ sheet: UISheetPresentationController) {\n");
    out.when(
        hooks.route_grabber,
        "  applyRouteGrabber(view, root, sheet, initial: true)\n",
    );
    if !hooks.live_routes() && !hooks.sheet_placements.is_empty() {
        out.push_str("  if #available(iOS 27.0, *) {\n    switch root.route {\n");
        for (route, word) in &hooks.sheet_placements {
            let _ = writeln!(out, "    case {route}: sheet.preferredPlacement = .{word}");
        }
        out.push_str("    default: break\n    }\n  }\n");
    }
    if hooks.live_routes() {
        out.push_str("  loadedRoutes(view)?.apply(root.route, to: sheet)\n");
    } else if !hooks.sheet_options.is_empty() {
        out.push_str("  switch root.route {\n");
        for (row, limit) in &hooks.sheet_options {
            let route = row.route.0 + 1;
            let _ = writeln!(out, "  case {route}:");
            out.when(
                row.edge_attached,
                "    sheet.prefersEdgeAttachedInCompactHeight = true\n",
            );
            for (property, preference) in [
                (
                    "prefersScrollingExpandsWhenScrolledToEdge",
                    row.scroll_expands(),
                ),
                (
                    "widthFollowsPreferredContentSizeWhenEdgeAttached",
                    row.width_follows(),
                ),
            ] {
                if let Some(value) = preference {
                    let _ = writeln!(out, "    sheet.{property} = {value}");
                }
            }
            if let Some(id) = limit {
                let _ = writeln!(out, "    sheet.largestUndimmedDetentIdentifier = {id}");
            }
        }
        out.push_str("  default: break\n  }\n");
    }
    out.when(hooks.sheet_stops, "  limitSheetStops(view, root, sheet)\n");
    out.push_str("}\n");
    if hooks.live_routes() || hooks.sheet_options.iter().any(|(_, id)| id.is_some()) {
        // The page can leave out the undimmed stop, which covers the presenter at every other one.
        let (guarded, limit) = if hooks.sheet_stops {
            (
                "",
                "sheet.largestUndimmedDetentIdentifier.flatMap(stops.firstIndex(of:))",
            )
        } else {
            (
                "let limit = sheet.largestUndimmedDetentIdentifier,\n    ",
                "stops.firstIndex(of: limit)",
            )
        };
        let _ = write!(
            out,
            r#"@MainActor func reportSheetInteraction(_ view: SessionView, _ root: ExactSceneEntry, _ sheet: UISheetPresentationController) -> Int32 {{
  guard {guarded}let generation = view.snapshot?.node(root.node)?.generation, let session = view.session
  else {{ return 0 }}
  let stops = sheet.detents.map(\.identifier)
  let selected = sheet.selectedDetentIdentifier ?? stops.first
  let live = {limit}.flatMap {{ last in
    selected.flatMap {{ stops.firstIndex(of: $0) }}.map {{ $0 <= last }}
  }} ?? false
  if root.presenterLive == live {{ return 0 }}
  return exact_session_set_sheet_interaction(session, root.visit, ExactContentOwnerId(node: root.node, generation: generation), live)
}}
"#
        );
    }
}

pub(super) fn sheet_options(
    plan: &exact_plan::Plan,
) -> Vec<(exact_plan::RouteSheetOptionsRow, Option<String>)> {
    plan.route_sheet_options
        .iter()
        .map(|o| {
            let route = o.route.0 + 1;
            let stop = plan.str(o.undimmed);
            let id = plan
                .sheet_stop(&plan.routes[o.route.0 as usize], stop)
                .and_then(|i| Some(identifier(Detent::parse(stop)?, "route", route, i)));
            (o.clone(), id)
        })
        .collect()
}

#[cfg(test)]
#[path = "window_hooks_tests.rs"]
mod tests;

const BORDER_PATTERNS: &str = "apple/border/BorderPatterns.swift";

impl super::SwiftHooks {
    pub(crate) fn resizable_split(&self) -> bool {
        self.window_host && self.route_splits.iter().any(|s| s.3 > s.2)
    }

    pub(crate) fn hides_panes(&self) -> bool {
        self.window_host && self.route_split && self.pane_choice
    }

    pub(crate) fn attach_window_sources(&self, sources: &mut Vec<PathBuf>) {
        let root = crate::root();
        if self.window_host {
            sources.group("swift", &["Navigation", "BackStack", "ModalPresent"]);
            sources.swift(self.back_history, "swift/HistoryPop");
            sources.swift(!self.account_view, "swift/WindowHost");
            sources.swift(self.route_split, "panes/SplitHost");
        }
        sources.swift(
            self.window_split_acceptance,
            "tests/swift/WindowSplitChecks",
        );
        if self.resident
            || self.navigation_acceptance
            || self.tabs_acceptance
            || self.notes_acceptance
        {
            sources.push(root.join("apple/development/Visibility.swift"));
        }
        if self.resident {
            sources.group("development", &["Input", "Listener", "FrameSpan"]);
        }
        sources.swift(self.tabs_acceptance, "development/Input");
        if self.notes_acceptance {
            let patterns = root.join(BORDER_PATTERNS);
            if !sources.contains(&patterns) {
                sources.push(patterns);
            }
            sources.push(root.join("apple/development/Input.swift"));
            sources.group(
                "tests/swift",
                &[
                    "Notes",
                    "Comparison",
                    "Fixtures",
                    "Drawing",
                    "SceneChecks",
                    "Buttons",
                    "Fields",
                    "Timing",
                    "Back",
                    "WireNotes",
                ],
            );
        }
    }
}

/// Emit `SessionView` extension methods for `WindowHost`, `SplitHost`, and `ExactApp` session
/// creation (compiling to `@inline(__always)` zero-cost stubs when unselected, `P9`).
pub(super) fn emit_session_hooks(out: &mut String, hooks: &super::SwiftHooks) {
    // An account scene lives for one mount. Never export its navigation to another login.
    let activity = hooks.window_host && !hooks.account_view;
    let scenes = hooks.window_host && hooks.account_windows;
    let live = hooks.live_routes() && hooks.window_host;
    let cases = |scope: &str, specs: &[(u32, Vec<String>)]| {
        let mut cases = String::new();
        for (key, words) in specs {
            let detents = route_order(words)
                .into_iter()
                .map(|(i, stop)| swift_detent(stop, scope, *key, i))
                .collect::<Vec<_>>();
            if !detents.is_empty() {
                let _ = writeln!(cases, "    case {key}: return [{}]", detents.join(", "));
            }
        }
        cases
    };
    let mut body = String::new();
    if live {
        body.push_str("loadedRoutes(self)?.detents(self, route, visit)");
    } else if hooks.window_host {
        for (scope, key, specs) in [
            ("route", "route", &hooks.route_detents),
            ("page", "page.site", &hooks.page_detents),
        ] {
            let arms = cases(scope, specs);
            if arms.is_empty() {
                continue;
            }
            if key == "page.site" {
                body.push_str("\n    guard let tag = controllers[visit]?.viewIfLoaded?.tag, let node = UInt32(exactly: tag), let page: ExactSceneSite = snapshot?.row(node, .site) else { return nil }");
            }
            let _ = write!(
                body,
                "\n    switch {key} {{\n{arms}    default: break\n    }}"
            );
        }
        if !body.is_empty() {
            body.push_str("\n    return nil\n  ");
        }
    }
    methods! { out;
        !body.is_empty(), "declaredRouteDetents(_ route: UInt32, visit: UInt64) -> [UISheetPresentationController.Detent]?" =>
            &body, "nil";
    }
    out.when(activity, "  private func ensureWindowHost() -> WindowHost { if let h = windowHost as? WindowHost { return h }; let h = WindowHost(); windowHost = h; return h }\n");
    methods! { out;
        activity, "publishWindowActivity()" => "ensureWindowHost().publishActivity(self)";
        activity || scenes, "drainWindowIntents()" =>
            if scenes { "AccountScenes.open(askedBy: self)" } else { "ensureWindowHost().drainIntents(self)" };
        activity, "syncWindowAuthFence()" => "ensureWindowHost().syncAuthFence(self)";
        activity, "exportWindowRestorationActivity() -> NSUserActivity?" =>
            "ensureWindowHost().exportRestorationActivity(self)", "nil";
        activity, "restoreWindowActivity(_ activity: NSUserActivity) -> Bool" =>
            "ensureWindowHost().restoreActivity(self, activity)", "false";
        activity, "isWindowAtURL(_ url: String) -> Bool" => "ensureWindowHost().committedWebpageURL == url", "false";
    }
    let split = hooks.window_host && hooks.route_split;
    let widths = || {
        let entries = hooks
            .route_splits
            .iter()
            .map(|(route, w, min, max)| format!("{route}: (width: {w}, min: {min}, max: {max})"))
            .collect::<Vec<_>>();
        if entries.is_empty() {
            "[:]".to_owned()
        } else {
            format!("[{}]", entries.join(", "))
        }
    };
    methods! { out;
        split, "routeSplitWidths() -> [UInt32: (width: CGFloat, min: CGFloat, max: CGFloat)]" =>
            &widths(), "[:]";
    }
    out.when(split, "  private func ensureSplitHost() -> SplitHost { if let h = splitHost as? SplitHost { return h }; let h = SplitHost(); splitHost = h; return h }\n");
    methods! { out;
        split, "syncSplitColumns(_ outlet: UInt32, _ entries: [ExactSceneEntry], animatePush: Bool, _ build: (ExactSceneEntry) -> UIViewController, _ makeNav: (UInt32) -> UINavigationController) -> Bool" =>
            "ensureSplitHost().syncColumns(self, outlet: outlet, entries: entries, animatePush: animatePush, buildController: build, makeNavController: makeNav)", "false";
        split, "splitColumnCount(_ outlet: UInt32) -> Int" =>
            "(splitHost as? SplitHost)?.columnCount(outlet: outlet) ?? 0", "0";
        split, "layoutSplitColumns(_ outlet: UInt32)" =>
            "(splitHost as? SplitHost)?.layoutColumns(self, outlet: outlet)";
        split, "splitColumnNavs() -> [UINavigationController]" =>
            "(splitHost as? SplitHost)?.allSecondaryNavs() ?? []", "[]";
        split, "splitColumnOwner(_ nav: UINavigationController) -> (outlet: UInt32, column: UInt32)?" =>
            "(splitHost as? SplitHost)?.owner(of: nav)", "nil";
        split, "splitColumnNav(_ outlet: UInt32, _ column: UInt32) -> UINavigationController?" =>
            "(splitHost as? SplitHost)?.nav(outlet: outlet, column: column)", "nil";
        split, "teardownSplitColumns(_ outlet: UInt32)" =>
            "(splitHost as? SplitHost)?.teardownSecondaryColumns(outlet: outlet)";
        split, "disposeSplitHost()" => "(splitHost as? SplitHost)?.dispose(); splitHost = nil";
    }
    if hooks.window_host && hooks.in_app_abi {
        let create = super::in_app_constructor(hooks.in_app_styled);
        let (_, measure) = super::measurement(hooks.in_app_styled);
        let (links, keep) = super::session_links(hooks.resident);
        let _ = writeln!(
            out,
            "  func createSessionInApp(_ app: UnsafeMutableRawPointer, _ id: UInt64, _ primary: Bool, _ rooted: Bool, _ w: Float, _ h: Float, _ font: Float, _ openAtCreation: Bool) -> UnsafeMutableRawPointer? {{\n    let box = Unmanaged.passRetained(WeakSessionBox(self)).toOpaque()\n    let made = exact_session_{create}(app, id, primary, rooted, w, h, font, {measure}, {links}, nil, 0, box, exactWakeSessionBox, exactDropSessionBox)\n    {keep}return made\n  }}"
        );
    } else {
        out.push_str("  @inline(__always) func createSessionInApp(_ app: UnsafeMutableRawPointer, _ id: UInt64, _ primary: Bool, _ rooted: Bool, _ w: Float, _ h: Float, _ font: Float, _ openAtCreation: Bool) -> UnsafeMutableRawPointer? { nil }\n");
    }
}

/// Emit top-level `ExactApp` lifecycle and RAII `WeakSessionBox` callbacks when linked.
pub(super) fn emit_app_hooks(out: &mut String, delivery: bool, carrier: bool) {
    out.push_str(
        "final class WeakSessionBox {\n  weak var view: SessionView?\n  init(_ view: SessionView) { self.view = view }\n}\n",
    );
    out.push_str(
        "func exactWakeSessionBox(_ ctx: UnsafeMutableRawPointer?) {\n  guard let ctx else { return }\n  let box = Unmanaged<WeakSessionBox>.fromOpaque(ctx).takeUnretainedValue()\n  DispatchQueue.main.async { box.view?.syncWindowAuthFence() }\n}\n",
    );
    out.push_str(
        "func exactDropSessionBox(_ ctx: UnsafeMutableRawPointer?) {\n  guard let ctx else { return }\n  Unmanaged<WeakSessionBox>.fromOpaque(ctx).release()\n}\n",
    );
    let (selected, close) = if delivery {
        out.push_str(include_str!("../../../delivery/swift/WindowDelivery.swift"));
        out.push_str(if carrier {
            include_str!("../../../delivery/swift/WindowCarrierRelease.swift")
        } else {
            r#"
private struct WindowRelease {
  let plan: Data
  init?(_ delegate: AppDelegate) {
    guard let data = DeliveryHost.loadPlan(attachedTo: delegate) else { return nil }
    plan = data
  }
}
"#
        });
        (
            "WindowDelivery.selected(for: delegate).plan ?? ",
            "  DeliveryHost.detach(from: delegate)\n",
        )
    } else {
        ("", "")
    };
    let _ = writeln!(
        out,
        r#"@MainActor
func ensureSharedExactApp(_ delegate: AppDelegate, _ slot: inout UnsafeMutableRawPointer?) -> UnsafeMutableRawPointer? {{
  if let existing = slot {{ return existing }}
  guard let data = try? {selected}loadBundledPlan() else {{ return nil }}
  let created = data.withUnsafeBytes {{ exact_app_create($0.bindMemory(to: UInt8.self).baseAddress, $0.count) }}
  slot = created
  return created
}}
func destroySharedExactApp(_ delegate: AppDelegate, _ slot: inout UnsafeMutableRawPointer?) {{
  if let existing = slot {{ exact_app_destroy(existing) }}
{close}  slot = nil
}}"#
    );
}

#[derive(Clone, Copy, Debug, Default)]
pub(crate) struct OwnerPolicy {
    pub arrangement: bool,
    pub route_bar: bool,
    pub edge_bar: bool,
    pub enabled: bool,
    pub keep_height: bool,
    pub owner_keyboard: bool,
    pub keyboard_guide: bool,
    pub keyboard_tracking: bool,
    pub chain: bool,
    pub insets: selection::inset_readers::InsetReaders,
    pub reloadable: bool,
    pub vertical_bar: bool,
    pub sidebar: bool,
    pub bar_width: bool,
    pub bar_guide: bool,
    pub view_geometry: bool,
    pub size_classes: bool,
    pub document_regions: bool,
    pub inspector: bool,
    pub search_detail: bool,
    pub search_controls: bool,
    pub search_tokens: bool,
    pub reorder_credit: bool,
    pub section_reorder: bool,
    pub element_scroll: bool,
    pub resize_end: bool,
    pub smooth_end: bool,
    pub smooth_row: bool,
    pub scroll_policy: bool,
    pub scroll_content_inset: bool,
    pub view_margins: bool,
    pub controller_margins: bool,
    pub scroll_phase: bool,
    pub scroll_geometry: bool,
    pub scroll_indicators: bool,
    pub scroll_drag_start: bool,
    pub scroll_drag_end: bool,
    pub snap_changes: bool,
    pub status_bar_ports: bool,
    pub sibling_scrolls: bool,
    pub scroll_changes: bool,
    pub scroll_completion: bool,
}

impl OwnerPolicy {
    pub(crate) fn select_geometry(
        &mut self,
        plan: &exact_plan::Plan,
        resident: bool,
        dynamic_core: bool,
        canvas: bool,
    ) -> bool {
        let reloadable = resident || dynamic_core;
        self.document_regions |= reloadable;
        // The starter plan has no readers. A later plan can measure a view or scroll port.
        self.scroll_geometry |= reloadable && !canvas;
        self.scroll_phase |= reloadable && !canvas;
        self.view_geometry |= reloadable && !canvas;
        self.reloadable = reloadable && !canvas;
        self.enabled || resident || self.view_geometry || selection::fold_env(plan)
    }

    pub(crate) fn reports_owners(self) -> bool {
        self.enabled || self.reloadable
    }

    pub(crate) fn samples_bands(self) -> bool {
        self.reloadable || self.chain || self.owner_band()
    }

    fn owner_band(self) -> bool {
        self.insets.reserved || self.vertical_edge() || self.sidebar || self.keyboard_guide
    }

    fn vertical_edge(self) -> bool {
        self.vertical_bar || self.bar_width
    }
}

fn fitted_routes(specs: &[(u32, Vec<String>)]) -> impl Iterator<Item = u32> + '_ {
    specs
        .iter()
        .filter(|(_, stops)| stops.iter().any(|stop| stop == "fit-content"))
        .map(|(route, _)| *route)
}

pub(crate) fn owner_policy(plan: &exact_plan::Plan) -> OwnerPolicy {
    use exact_schema::{safe_area, PropId, StyleId};
    let has = |prop| selection::native_property(plan, &[prop]);
    let listens = |event| selection::listens(plan, event);
    let widget = selection::property_values(plan, PropId::InteractiveWidget)
        .next()
        .and_then(|code| selection::literal_string(plan, code));
    let insets = selection::inset_readers::inset_readers(plan);
    let hatch = |name: &str| {
        insets.routed
            && selection::property_values(plan, PropId::Hatch)
                .any(|code| selection::literal_string(plan, code) == Some(name))
    };
    let arrangement = hatch("arranged-panes");
    let inspector = selection::attached_inspectors(plan);
    let keyboard_reader = exact_core_plan::geometry_keyboard(plan);
    let owner_keyboard = inspector
        || insets.routed
            && (selection::uikit_search(plan)
                || plan.bindings.iter().any(|b| b.is_style(StyleId::SafeArea)));
    let chain = selection::native_chain(plan);
    let bar_width = exact_core_plan::geometry_bar(plan)
        || selection::style_reads(plan, |_, _, s| {
            exact_kernel_style::style::env::reads_bar_inset(s)
        });
    let (vertical_bar, sidebar) = exact_core_plan::geometry_chrome(plan);
    OwnerPolicy {
        chain,
        insets,
        reloadable: false,
        bar_width,
        bar_guide: exact_core_plan::geometry_bar_guide(plan),
        vertical_bar,
        sidebar,
        size_classes: selection::size_classes(plan),
        view_geometry: exact_core_plan::geometry_view(plan)
            || selection::view_region_styles(plan)
            || selection::readable_rows(plan),
        arrangement,
        route_bar: hatch("navigation-bar"),
        edge_bar: selection::scroll_edge_bar(plan),
        scroll_policy: selection::native_property(plan, &safe_area::SCROLL_PROPERTIES),
        scroll_content_inset: has(PropId::ScrollContentInset),
        controller_margins: has(PropId::RespectsSystemMinimumLayoutMargins)
            || selection::style_reads(plan, |id, _, s| {
                id == StyleId::SafeArea as u16 && s.starts_with("controller ")
            }),
        view_margins: selection::native_property(plan, &safe_area::MARGIN_PROPERTIES),
        // UIKit extends the detail under the primary and supplies its safe area.
        enabled: plan.route_splits.iter().any(|s| s.max_pane > s.min_pane)
            || plan.pane_slots().next().is_some()
            || chain
            || bar_width
            || vertical_bar
            || sidebar
            || arrangement
            || widget.is_some()
            || insets.controller
            || owner_keyboard
            || keyboard_reader
            // Fitted sheets need the controller's safe area before their content resizes.
            || fitted_routes(&route_detent_specs(plan)).next().is_some()
            || exact_core_plan::native_tables::page_stops(plan).any(|(_, words)| words.iter().any(|word| word == "fit-content")),
        document_regions: insets.regions
            || selection::style_reads(plan, |_, _, s| selection::reads_layout_region(s)),
        owner_keyboard: owner_keyboard || keyboard_reader,
        keyboard_guide: exact_core_plan::geometry_keyboard_guide(plan),
        keyboard_tracking: exact_core_plan::geometry_keyboard_tracking(plan),
        inspector,
        search_controls: selection::search_controls(plan),
        search_tokens: exact_core_plan::search_tokens(plan),
        search_detail: owner_keyboard && has(PropId::SearchResultsPlacement),
        scroll_phase: exact_core_plan::geometry_scroll_phase(plan),
        scroll_geometry: selection::geometry_scroll(plan),
        scroll_indicators: selection::scroll_indicators(plan),
        scroll_drag_start: exact_core_plan::scroll_drags(plan),
        scroll_drag_end: selection::scroll_drag_end(plan),
        snap_changes: exact_core_plan::snap_changes(plan),
        status_bar_ports: arrangement || super::multiple_ports(plan),
        sibling_scrolls: super::sibling_scrolls(plan),
        scroll_changes: listens(exact_plan::EventKind::Scroll),
        scroll_completion: listens(exact_plan::EventKind::Scrollend)
            || exact_core_plan::snap_changes(plan)
            || exact_core_plan::presentation::has_swipe_toggles(plan),
        reorder_credit: insets.scroll_credit && has(PropId::ReorderFor),
        section_reorder: exact_core_plan::lists::uses_section_reorder(plan),
        element_scroll: exact_core_link::plan_uses_element_scroll(plan),
        resize_end: exact_core_plan::any_command(plan, |name, n| {
            name == "scrollIntoView" && n == 4
        }),
        smooth_end: selection::smooth_end_reveal(plan),
        smooth_row: selection::smooth_row_reveal(plan),
        keep_height: owner_keyboard
            || (insets.routed && keyboard_reader)
            || matches!(widget, Some("overlays-content" | "resizes-visual")),
    }
}

/// The Swift test that the route of `entry` fits its sheet to its content.
pub(super) fn fits_route(hooks: &super::SwiftHooks, host: &str) -> Option<String> {
    if hooks.live_routes() {
        return Some(format!("loadedRoutes({host})?.fits({host}, entry) == true"));
    }
    let fit: Vec<_> = fitted_routes(&hooks.route_detents).collect();
    let pages: Vec<_> = fitted_routes(&hooks.page_detents).collect();
    let mut choices = Vec::new();
    if !fit.is_empty() {
        choices.push(format!("({fit:?} as [UInt32]).contains(entry.route)"));
    }
    if !pages.is_empty() {
        let overrides: Vec<_> = hooks
            .route_detents
            .iter()
            .map(|(route, _)| *route)
            .collect();
        let guard = if overrides.is_empty() {
            String::new()
        } else {
            format!("!({overrides:?} as [UInt32]).contains(entry.route) && ")
        };
        choices.push(format!("{guard}({host}.snapshot?.row(entry.node, .site) as ExactSceneSite?).map({{ ({pages:?} as [UInt32]).contains($0.site) }}) == true"));
    }
    (!choices.is_empty()).then(|| choices.join(" || "))
}

pub(super) fn emit_owner_hooks(out: &mut String, hooks: &super::SwiftHooks) {
    // Only the native scene catalogue declares the margin tables these writers read.
    let universal = hooks.universal_readers();
    let reloaded_margins = hooks.native_hints && universal;
    let policy = hooks.owner;
    let insets = policy.insets;
    let live = hooks.live_routes();
    fn reader(name: &str, value: impl std::fmt::Display) -> String {
        format!("@MainActor func {name}(_ view: SessionView) -> Bool {{ {value} }}\n")
    }
    let inset_reader = |name, field, fixed| {
        if live {
            let value = format!("loadedRoutes(view)?.insets.{field} == true");
            reader(name, value)
        } else {
            reader(name, fixed)
        }
    };
    swift_sources! { out;
        hooks.window_host && (policy.controller_margins || reloaded_margins) => [include_str!("../../../swift/ControllerMargins.swift")];
        policy.view_margins || reloaded_margins => [include_str!("../../../swift/ViewMargins.swift")];
        (policy.size_classes || policy.reloadable) && !hooks.canvas => [include_str!("../../../swift/SizeClasses.swift")];
        policy.view_geometry && !hooks.canvas => [include_str!("../../../swift/ViewGeometry.swift")];
        policy.keyboard_tracking => [include_str!("../../../keyboard/KeyboardEdges.swift")];
        policy.keyboard_guide => [
            r#"@MainActor func followsKeyboardGuide(_ screen: ScreenController) -> Bool { true }
@MainActor func readKeyboardGuide(_ view: UIView, _ band: inout ExactNativeBand) {
  guard let (kind, frame) = KeyboardHost.keyboardGuide(in: view) else { return }
  band.available = 1
  band.keyboard_kind = kind
  band.keyboard_frame = ExactSegmentRect(
    x: Float(frame.minX), y: Float(frame.minY),
    width: Float(frame.width), height: Float(frame.height))
"#,
            super::swift(policy.keyboard_tracking, "  KeyboardEdges.read(view, into: &band)\n", ""),
            r#"}
@MainActor func keyboardGuideMoved(_ screen: ScreenController) {
  for view in screen.sessions {
    view.scheduleViewportUpdate()
"#,
            super::swift(hooks.window_host, "    refreshMountedOwners(view)\n", ""),
            "  }\n}\n"
        ];
    }
    if policy.samples_bands() {
        out.push_str(&inset_reader("wantsReserved", "reserved", insets.reserved));
        swift_sources! { out;
            policy.reloadable => [r#"@MainActor func readsNativeHierarchy(_ view: SessionView, routed: Bool = false) -> Bool {
  guard let session = view.session else { return false }
  return exact_session_reads_native_hierarchy(session, routed)
}
"#] else &reader("readsNativeHierarchy", policy.chain);
        }
        writeln!(out, "let readsOwnerBand = {}", policy.owner_band()).unwrap();
        writeln!(out, "let readsVerticalBarEdge = {}", policy.vertical_edge()).unwrap();
    }
    if !hooks.chrome_badges {
        no_chrome_badges(out);
    }
    swift_sources! { out;
        policy.scroll_indicators || (universal && hooks.scroll) => [r#"@MainActor func applyScrollIndicators(_ view: UIView, _ node: ExactSceneNode) {
  guard node.flags & SceneFlag.scrolls != 0, let scroll = view as? UIScrollView else { return }
  let visible = node.flags & SceneFlag.scrollbarHidden == 0
  if scroll.showsVerticalScrollIndicator != visible { scroll.showsVerticalScrollIndicator = visible }
  if scroll.showsHorizontalScrollIndicator != visible { scroll.showsHorizontalScrollIndicator = visible }
}
"#]
            else "@inline(__always) func applyScrollIndicators(_ view: UIView, _ node: ExactSceneNode) {}\n";
    }
    let arranged = policy.arrangement && hooks.window_host && hooks.scroll;
    let route_bar = policy.route_bar && hooks.window_host;
    let detail = hooks.header_search && policy.search_detail;
    let actions = hooks.window_host && hooks.accessibility_actions;
    let stack_insets = hooks.window_host && (policy.chain || policy.reloadable);
    let drag = hooks.hrefs && hooks.drag_links;
    if drag {
        super::super::emit_drag_files(out, hooks.drag_files, false);
        swift_sources!(out; hooks.drag_files => [include_str!("../../../motion/LinkFiles.swift")]
            else "@MainActor func linkFileItems(_ photos: [LinkPhoto]) -> [UIDragItem] { [] }\n");
    }
    swift_sources! { out;
        hooks.hrefs && (hooks.drag_links || hooks.spring_links) => [include_str!("../../../swift/LinkHit.swift")];
        hooks.menu_interactions || (hooks.hrefs && hooks.drag_links) => [include_str!("../../../swift/LinkPreview.swift")];
        hooks.file_drops => [include_str!("../../../motion/FileDropFilter.swift")];
        drag || hooks.file_drops => [include_str!("../../../motion/LocalTransfer.swift")];
        drag => [
            include_str!("../../../swift/LinkOffer.swift"),
            include_str!("../../../swift/DragLinks.swift")
        ] else "@inline(__always) func bindDragLink(_ host: SessionView, _ view: UIView, _ node: ExactSceneNode?) {}\n";
        hooks.menu_interactions && !drag => ["@inline(__always) func linkLiftParameters(_ scene: Snapshot, _ id: UInt32, _ view: UIView) -> UIPreviewParameters? { nil }\n"];
        hooks.file_drops || (hooks.hrefs && hooks.local_drops) => [
            include_str!("../../../motion/LocalDrop.swift"),
            include_str!("../../../motion/DropLinks.swift")
        ] else "@inline(__always) func bindLinkDestination(_ host: SessionView, _ view: UIView) {}\n";
        hooks.hrefs && hooks.spring_links => [include_str!("../../../swift/SpringLinks.swift")]
            else "@inline(__always) func bindSpringLink(_ host: SessionView, _ view: UIView, _ node: ExactSceneNode?) {}\n";
        arranged || detail => [include_str!("../../../panes/ContentPane.swift")];
        arranged || route_bar => [include_str!("../../../panes/ArrangementBar.swift")];
        actions && !hooks.test_identifiers => ["typealias IdentifiedNavigationBar = UINavigationBar\n"];
        actions => [include_str!("../../../accessibility/NavigationActions.swift")];
        !actions && stack_insets => ["class RouteStack: UINavigationController {}\n"];
        !actions && !stack_insets => ["typealias RouteStack = UINavigationController\n"];
        stack_insets => [r#"// UIKit can change the stack's own safe area without moving the visible page.
extension RouteStack {
  override func viewSafeAreaInsetsDidChange() {
    super.viewSafeAreaInsetsDidChange()
    guard let content = topViewController?.viewIfLoaded as? SceneContent,
      content.window != nil, let host = content.host, readsNativeHierarchy(host)
    else { return }
    host.scheduleOwnerReport(content)
  }
}
"#];
        hooks.route_zoom => [include_str!("../../../swift/RouteZoom.swift")];
        hooks.shared_elements => [include_str!("../../../motion/SharedElements.swift")];
        hooks.shared_elements && hooks.images => [r#"
/// Until it has its own pixels, an image shows those of the one that it shares a name with.
func lendPixels(_ view: UIView, from source: UIView) {
  guard let view = view as? SceneImageView, view.displayedImage == nil else { return }
  view.displayedImage = (source as? SceneImageView)?.displayedImage
}
"#];
        route_bar => [include_str!("../../../panes/RouteBar.swift")]
            else "typealias WindowScreen = ClockScreen\n";
        hooks.page_grounds && hooks.appearance => [include_str!("../../../swift/ClockScreen.swift")]
            else "typealias ClockScreen = LaunchScreen\n";
        policy.edge_bar && hooks.window_host && hooks.scroll => [include_str!("../../../swift/ScrollEdgeBar.swift")];
        arranged => [include_str!("../../../panes/ArrangementHost.swift")];
    }
    let owner = policy.reports_owners();
    let live_only = policy.reloadable && !policy.enabled;
    if !detail {
        out.push_str(r#"@MainActor @inline(__always) func bindSearchPanes(_ host: SessionView, _ scene: Snapshot, _ geometry: inout [UInt32]) {}
@MainActor @inline(__always) func resultParent(_ host: SessionView, _ id: UInt32) -> UIView? { nil }
@MainActor @inline(__always) func replacedSearchRoot(_ host: SessionView, _ scene: Snapshot) -> Bool { false }
@MainActor @inline(__always) func layoutSearchPanes(_ host: SessionView) {}
@MainActor @inline(__always) func reportSearchOwners(_ host: SessionView) {}
@MainActor @inline(__always) func revealSearchResults(_ host: SessionView, _ bar: UISearchBar) {}
@MainActor @inline(__always) func searchSidebar(_ host: SessionView, _ outlet: UInt32, _ frame: CGRect) -> CGRect { frame }
"#);
    }
    let mounted = hooks.window_host || hooks.alerts;
    swift_sources! { out;
        live => [r#"@MainActor func usesLoadedOwners(_ view: SessionView, routed: Bool = false) -> Bool {
  if routed, loadedRoutes(view)?.insets.below_bar == true { return false }
  if readsNativeHierarchy(view, routed: routed) { return true }
  guard let routes = loadedRoutes(view) else { return false }
  return routes.hasFit || (routes.insets.controller && (!routed || routes.insets.routed))
}
"#];
        live || (owner && hooks.window_host && insets.routed && !insets.below_bar) =>
            [&reader("usesOwnerViewport", super::swift(live, "usesLoadedOwners(view, routed: true)", "true"))];
        hooks.fold_env && policy.document_regions => [&reader("usesDocumentRegions", true)];
        live || (insets.regions && mounted) => [&inset_reader("usesOwnerRegions", "regions", true)];
        owner && hooks.window_host => [
            "@MainActor func refreshMountedOwners(_ view: SessionView) {\n",
            super::swift(live_only, "  guard usesLoadedOwners(view) else { return }\n", ""),
            super::swift(arranged, "  reportArrangedOwners(view)\n", ""),
            r#"  reportSearchOwners(view)
  for controller in view.controllers.values {
    if let content = controller.viewIfLoaded as? SceneContent, content.window != nil {
      view.scheduleOwnerReport(content)
    }
  }
}
"#
        ];
        policy.owner_keyboard && mounted =>
            [&reader("usesOwnerKeyboard", true)];
        policy.owner_keyboard && hooks.window_host => [r#"@MainActor func refreshOwnerKeyboards(_ view: SessionView) {
  refreshMountedOwners(view)
}
"#];
        policy.keep_height => [&reader("keepsViewportHeight", true)];
        live || insets.keyboard => [&inset_reader("readsKeyboardHeight", "keyboard", true)];
        hooks.snap => [include_str!("../../../swift/SnapAreas.swift")];
        hooks.snap && policy.snap_changes => [
            include_str!("../../../scroll/SnapChanges.swift"),
            r#"@MainActor private func postSnapChange(
  _ host: SessionView, _ scene: Snapshot, _ target: ExactSceneTarget, _ value: String
) -> Bool {
  guard let shown = scene.nativeTarget(target.node) else { return false }
  return host.postNativeInput(shown, .scrollsnapchange, value: value)
}
"#];
    }
    let needs_credit = live
        || (hooks.gestures && policy.reorder_credit)
        || ((hooks.snap || hooks.field || hooks.view_timelines) && insets.scroll_credit)
        || (policy.element_scroll && (insets.padding || insets.scroll_credit));
    let viewport = hooks.scroll && hooks.viewport;
    let credit = needs_credit && viewport;
    let credit_reader = hooks.gestures
        || policy.element_scroll
        || hooks.snap
        || hooks.view_timelines
        || (hooks.field && hooks.scroll);
    swift_sources! { out;
        credit => [r#"struct ReorderClearance: Equatable { let edges: UIEdgeInsets }
@MainActor func reorderCredit(_ view: SessionView, _ id: UInt32) -> UIEdgeInsets {
  view.scrollInsets.applied[id]?.reorder.edges ?? .zero
}
"#];
        !credit && viewport => ["struct ReorderClearance: Equatable { @inline(__always) init(edges: UIEdgeInsets) {} }\n"];
        !credit && credit_reader => ["@inline(__always) func reorderCredit(_ view: SessionView, _ id: UInt32) -> UIEdgeInsets { .zero }\n"];
    }
    let padding = insets.padding || live;
    if padding && viewport {
        let apply = "(_ view: SessionView) {\n  view.applyScrollInsets(cover: view.viewportCover, barChanges: [])\n}\n";
        swift_sources! { out;
            !owner => ["@MainActor func refreshScrollTerms", apply];
            insets.dynamic_padding && !live => ["@MainActor func refreshUnpublishedPadding", apply];
            live => [r#"@MainActor func refreshUnpublishedPadding(_ view: SessionView) {
  guard loadedRoutes(view)?.insets.dynamic_padding == true else { return }
  view.applyScrollInsets(cover: view.viewportCover, barChanges: [])
}
"#];
        }
        out.push_str(&inset_reader("usesScrollPadding", "padding", true));
    }
    let editor = hooks.textarea && !hooks.worker_engine && hooks.native_hints;
    let scroll_policy = viewport && !hooks.canvas && (policy.scroll_policy || universal);
    swift_sources! { out;
        padding && viewport => [r#"@MainActor func stripBacking(_ view: UIView, _ frame: CGRect) -> CGRect {
  (view as? ViewportScroll)?.stripFrame(frame) ?? frame
}
@MainActor func stripClipWidth(_ view: UIView, _ width: CGFloat) -> CGFloat {
  guard let strip = view as? ViewportScroll else { return width }
  return width - strip.stripInsets.left - strip.stripInsets.right
}
"#];
        padding && (viewport || editor) => [r#"@MainActor func scrollPaddingHook(_ view: SessionView, _ revision: UInt64, _ node: UInt32) -> ExactScrollClearance? {
  guard let session = view.session else { return nil }
  var insets = ExactScrollClearance()
  return exact_session_scroll_clearance(session, revision, node, &insets) ? insets : nil
}
"#];
        padding && editor => [r#"@MainActor func creditTextPadding(_ view: SessionView, _ field: UITextView, _ edges: inout UIEdgeInsets) {
  guard let revision = view.snapshot?.header.revision,
    let paid = scrollPaddingHook(view, revision, UInt32(clamping: field.tag))?.credit else { return }
  // Automatic adjustment can switch off when deducting the band makes the text fit.
  let covered = max(paid.top, paid.left, paid.bottom, paid.right) > 0
  let policy: UIScrollView.ContentInsetAdjustmentBehavior = covered ? .always : .automatic
  if field.contentInsetAdjustmentBehavior != policy { field.contentInsetAdjustmentBehavior = policy }
  let adjusted = field.adjustedContentInset
  let own = field.contentInset
  edges.top -= min(CGFloat(paid.top), max(0, adjusted.top - own.top))
  edges.left -= min(CGFloat(paid.left), max(0, adjusted.left - own.left))
  edges.bottom -= min(CGFloat(paid.bottom), max(0, adjusted.bottom - own.bottom))
  edges.right -= min(CGFloat(paid.right), max(0, adjusted.right - own.right))
}
"#];
        scroll_policy => [include_str!("../../../swift/ScrollPolicy.swift")];
        scroll_policy && (policy.scroll_content_inset || universal) => [r#"@MainActor func appliedScrollMarginWidth(_ view: SessionView, _ id: UInt32) -> CGFloat {
  guard let margin = view.scrollInsets.applied[id]?.policy?.content else { return 0 }
  return margin.left + margin.right
}
"#];
    }
    if owner && hooks.scroll {
        let active = match (live_only, live) {
            (false, _) => "true",
            (true, true) => "usesLoadedOwners(view)",
            (true, false) => "readsNativeHierarchy(view)",
        };
        out.push_str(&reader("usesScrollTerms", active));
        out.push_str(r#"@MainActor func refreshScrollTerms(_ view: SessionView, within owner: UIView? = nil) {
  if usesScrollTerms(view) {
    view.applyReportedInsets(within: owner)
  } else if owner == nil && usesScrollPadding(view) {
    view.applyScrollInsets(cover: view.viewportCover, barChanges: [])
  }
}
@MainActor func scrollTermsHook(_ view: SessionView, _ revision: UInt64, _ node: UInt32) -> ExactScrollTerms? {
  guard usesScrollTerms(view), let session = view.session else { return nil }
  var terms = ExactScrollTerms()
  return exact_session_scroll_terms(session, revision, node, &terms) ? terms : nil
}
"#);
    }
    let sheets = hooks.window_host && (hooks.modal_sheets || owner);
    super::page_ground::emit_sheet_ground(out, hooks);
    let grounds = hooks.appearance && hooks.page_grounds;
    return_if!(!sheets && !grounds);
    out.push_str(
        "@MainActor func sceneContentDidLayoutHook(_ view: SessionView, _ content: UIView) {\n",
    );
    // A bar can take its place after the page took its colour. A page that does not cover its new
    // area yet keeps the colour it has.
    out.when(
        grounds,
        r"  let id = UInt32(clamping: content.tag)
  if let fill = routeGround(view, id), content.backgroundColor != fill { paintFitSheet(view, id) }
",
    );
    out.when(
        sheets,
        "  guard let c = content as? SceneContent else { return }\n",
    );
    out.when(hooks.modal_sheets, "  view.sceneContentDidLayout(c)\n");
    out.when(owner, "  view.scheduleOwnerReport(c, layout: true)\n");
    out.push_str("}\n");
    return_if!(!sheets);
    out.when(hooks.modal_sheets, "@MainActor func scheduleModalBoundsSyncHook(_ view: SessionView) { view.scheduleModalBoundsSync() }\n");
    if let Some(fitted) = fits_route(hooks, "view") {
        out.push_str(include_str!("../../../swift/RouteFit.swift"));
        let _ = writeln!(
            out,
            r#"@MainActor func refreshFitOwner(_ view: SessionView, _ id: UInt32) {{
  guard let entry = view.entryByNode[id], entry.modal_group != 0,
    {fitted},
    let nav = view.modals.navigation[entry.modal_group], !nav.isBeingDismissed,
    let page = view.controllers[entry.visit], page.navigationController === nav,
    let sheet = nav.sheetPresentationController,
    let fit = objc_getAssociatedObject(sheet, RouteFit.key) as? RouteFit,
    fit.visit == entry.visit, fit.measure(view, page)
  else {{ return }}
  sheet.invalidateDetents()
}}
@MainActor func refreshFitDetents(_ view: SessionView, _ frames: Set<UInt32>, _ touched: Set<UInt32>) {{
  for nav in view.modals.navigation.values {{
    guard let tag = nav.viewControllers.first?.viewIfLoaded?.tag, let id = UInt32(exactly: tag),
      frames.contains(id) || touched.contains(id) else {{ continue }}
    refreshFitOwner(view, id)
  }}
}}"#
        );
    }
    if owner {
        let active = super::swift(live_only, " && usesLoadedOwners(view)", "");
        let below = super::swift(live, "loadedRoutes(view)?.insets.below_bar == true", "true");
        let stacked = format!(" && !({below} && view.snapshot?.entries.contains {{ $0.route == route && $0.modal_group == 0 && $0.column == 0 }} == true)");
        let stacked = super::swift(live || insets.below_bar, &stacked, "");
        writeln!(out, "@MainActor func acceptsOwner(_ view: SessionView, _ route: UInt32) -> Bool {{ route != 0{active}{stacked} }}").unwrap();
    }
}

fn no_chrome_badges(out: &mut String) {
    out.push_str(
        "@MainActor @inline(__always) func projectChromeBadge(_ host: SessionView, _ id: UInt32, _ item: UIBarButtonItem) {}\n\
         @MainActor @inline(__always) func refreshChromeBadges(_ host: SessionView, _ touched: Set<UInt32>?, _ ancestors: Set<UInt32>?) {}\n",
    );
}

/// Give isolated fold tests the same hooks as a linked app.
pub fn emit_fold_hooks(appearance: bool, scroll: bool) -> String {
    let mut out = String::from("import UIKit\n");
    let hooks = super::SwiftHooks {
        fold_env: true,
        scroll,
        native_hints: scroll,
        typography: true,
        appearance,
        ..Default::default()
    };
    hooks.emit_fold_hooks_body(&mut out);
    hooks.emit_scroll_links(&mut out);
    if scroll {
        out += super::super::list_placement::WINDOWED;
    }
    out
}

impl super::SwiftHooks {
    pub(crate) fn select_chrome_badges(&mut self, chrome: bool, sources: &mut Vec<PathBuf>) {
        self.chrome_badges = chrome && self.appearance;
        if self.chrome_badges {
            sources.push(crate::root().join("apple/swift/ChromeBadge.swift"));
            sources.swift(
                self.owner.inspector && self.window_host,
                "panes/InspectorPaint",
            );
        }
    }

    pub(crate) fn select_chrome_extras(
        &mut self,
        chrome: bool,
        plan: &exact_plan::Plan,
        reloadable: bool,
        sources: &mut Vec<PathBuf>,
    ) {
        self.select_chrome_badges(chrome, sources);
        self.header_default = chrome && (reloadable || selection::header_default(plan));
        self.bar_axis = chrome && (reloadable || exact_core_plan::bar_axis(plan));
        self.back_display = chrome && (reloadable || selection::back_title(plan));
        self.chrome_prominence = chrome
            && self.button
            && self.native_hints
            && (reloadable || selection::prominent_header_button(plan));
        self.chrome_readouts = chrome && (reloadable || selection::has_role(plan, &["status"]));
        sources.swift(self.chrome_readouts, "swift/ChromeReadout");
    }

    fn sidebar_lists(&self) -> bool {
        self.grouped_rows
            && self.owner.inspector
            && self.window_host
            && self.route_split
            && self.chrome_badges
    }

    pub(crate) fn select_list_paint(
        &mut self,
        plan: &exact_plan::Plan,
        dynamic: bool,
        sources: &mut Vec<PathBuf>,
    ) {
        self.pinned_headers = self.appearance && (dynamic || selection::pinned_headers(plan));
        self.grouped_rows =
            self.appearance && (dynamic || exact_core_plan::presentation::has_grouped_rows(plan));
        sources.swift(self.pinned_headers, "list-placement/SectionPinning");
        sources.swift(self.pinned_headers, "swift/SectionHeaders");
        self.swipe_actions =
            self.snap && (dynamic || exact_core_plan::presentation::has_swipe_groups(plan));
        sources.swift(self.swipe_actions, "list-placement/SwipeRow");
        sources.swift(self.swipe_actions, "swift/SwipeActions");
        let rests = dynamic || exact_core_plan::presentation::has_swipe_toggles(plan);
        sources.swift(self.snap && self.row_recycle && rests, "swift/SwipeRest");
        sources.swift(
            self.snap && self.row_recycle && self.appearance,
            "list-placement/PageReuse",
        );
        if self.grouped_rows {
            sources.push(crate::root().join("apple/swift/GroupedLines.swift"));
            sources.swift(true, "list-placement/GroupedTitle");
            sources.swift(
                dynamic || selection::readable_rows(plan),
                "list-placement/ReadableLines",
            );
            self.delete_rows =
                self.snap && (dynamic || exact_core_plan::presentation::has_grouped_delete(plan));
            sources.swift(self.delete_rows, "swift/DeleteDismissal");
            sources.swift(self.sidebar_lists(), "panes/SidebarList");
            self.sidebar_counts = self.sidebar_lists()
                && (dynamic || exact_core_plan::presentation::has_grouped_counts(plan));
            sources.swift(self.sidebar_counts, "panes/SidebarCount");
        }
    }

    pub(super) fn emit_scroll_base(&self, out: &mut String, scroll: &str) {
        return_if!(!self.appearance);
        if self.grouped_rows {
            out.push_str(
                r#"
nonisolated private let groupedInsets: (row: CGFloat, floor: CGFloat?) = MainActor.assumeIsolated {
  let inset = UITableView(frame: .zero, style: .insetGrouped).separatorInset
  let row = max(inset.left, inset.right)
  // Starting in iOS 27 a collection list consumes the space outside its bounds.
  if #available(iOS 27, *) { return (row, UIView().layoutMargins.left) }
  return (row, nil)
}
nonisolated var groupedSeparatorEnd: CGFloat { groupedInsets.row }
@_cdecl("exact_uikit_grouped_insets")
public func exactUIKitGroupedInsets(
  _ row: UnsafeMutablePointer<Float>, _ floor: UnsafeMutablePointer<Float>
) -> Bool {
  row.pointee = Float(groupedInsets.row)
  guard let local = groupedInsets.floor else { return false }
  floor.pointee = Float(local)
  return true
}
"#,
            );
            // Only a scene with image records can name a list symbol.
            out.push_str(if self.images {
                include_str!("../../../image-pipeline/GroupedSymbol.swift")
            } else {
                "@inline(__always) func groupedSymbol(_ snapshot: Snapshot, _ child: ExactSceneNode) -> Bool { false }\n"
            });
            if self.sidebar_lists() && !self.sidebar_counts {
                out.push_str(
                    r#"struct SidebarCount {
  static func link(_: Snapshot, _ row: UInt32) -> UInt32 { row }
  static func reset(_: UIView?) {}
  func select(_: SessionView, _: Snapshot, _: UInt32?) {}
}
"#,
                );
            }
            if !self.sidebar_lists() {
                out.push_str("struct SidebarLists {}\n");
            } else if !self.images {
                out.push_str(
                    r#"extension SessionView {
  @inline(__always) func currentImageSource(_ snapshot: Snapshot, _ id: UInt32) -> String { "" }
}
"#,
                );
            }
        } else {
            out.push_str(r#"struct GroupedLines {
  @inline(__always) func apply(_ host: SessionView, _ snapshot: Snapshot, _ touched: Set<UInt32>, _ ancestors: Set<UInt32>, _ sites: some Sequence<ExactSceneSite>) {}
  @inline(__always) func retire(_ id: UInt32, _ departing: Bool) {}
}
"#);
        }
        if self.gestures && (self.owner.section_reorder || self.owner.reloadable) {
            out.push_str(
                r#"@MainActor func hasReorderGrips(_ scroll: SceneScroll) -> Bool {
  let list: ExactSceneReorder? = scroll.host?.snapshot?.row(UInt32(scroll.tag), .reorder)
  return list?.flags == 1
}
"#,
            );
        }
        let mut base = scroll;
        for (name, selected) in [
            ("DeleteScroll", self.delete_rows),
            ("SwipeScroll", self.swipe_actions),
            ("SectionScroll", self.pinned_headers),
        ] {
            if selected {
                let _ = writeln!(out, "typealias {name}Base = {base}");
                base = name;
            }
        }
        let _ = writeln!(out, "typealias SceneScrollBase = {base}");
        out.when(!self.pinned_headers, "@inline(__always) func applySectionHeaders(_ host: SessionView, _ snapshot: Snapshot, _ owners: Set<UInt32>, _ touched: Set<UInt32>) {}\n");
    }

    fn emit_fold_hooks_body(&self, out: &mut String) {
        let (paint_lookup, paint_layers, capture_layers) = if self.appearance {
            ("host.layers[node]", "frames.compactMap { id in !replaced.contains(id) ? view.layers[id].map { (id, $0) } : nil }", "view.layers")
        } else {
            ("nil", "[]", "[:]")
        };
        let height_policy = if self.transform {
            ", heightPolicy: { id in (view.snapshot?.row(id, .transform) as ExactSceneTransform?).map { ($0.transitions & 16) == 0 && ($0.transitions & 8) != 0 } ?? false }"
        } else {
            ""
        };
        let columns = if self.hides_panes() {
            "paneColumnFrames(view, activeCols, height)"
        } else {
            "FoldHost.columnFrames(session: view.session, activeCols: activeCols, height: height)"
        };
        let _ = write!(
            out,
            "@MainActor func prepareFoldHost(_ view: SessionView) {{ FoldHost.ensure(on: view) }}\n\
             @MainActor func sendViewportSample(_ view: SessionView, _ session: UnsafeMutableRawPointer, _ size: CGSize, _ font: Float, _ insets: ExactSafeAreaInsets, _ changed: Bool) -> Int32? {{ FoldHost.ensure(on: view).sendSample(session: session, view: view, size: size, font: font, insets: insets, changed: changed) }}\n\
             @MainActor func engineSplitColumnFrames(_ view: SessionView, activeCols: [UInt32], height: CGFloat) -> [CGRect] {{ {columns} }}\n\
             @MainActor func settleFoldDisplay(_ view: SessionView) {{ FoldHost.attached(to: view)?.settleDisplayed() }}\n\
             @MainActor func closeFoldHost(_ view: SessionView) {{ FoldHost.detach(from: view) }}\n\
             @MainActor func foldInstantFrame(_ view: SessionView, _ id: UInt32, _ object: UIView, _ target: UIView) -> Bool {{ FoldHost.attached(to: view)?.instantFrame(id, object, target) ?? false }}\n\
             @MainActor func foldFrameView(_ view: SessionView, _ id: UInt32, _ object: UIView, _ apply: () -> Void) {{ if let host = FoldHost.attached(to: view) {{ host.recordViewFrame(id, object, apply) }} else {{ apply() }} }}\n\
             @MainActor func cancelFoldAnimations(_ host: SessionView, _ layer: CALayer, verticalOnly: Bool) {{ FoldHost.attached(to: host)?.cancelFoldAnimations(on: layer, verticalOnly: verticalOnly) }}\n\
             @MainActor func cancelFoldViewAnimations(_ host: SessionView, _ view: UIView) {{ FoldHost.attached(to: host)?.cancelFoldAnimations(on: view.layer, verticalOnly: false) }}\n\
             @MainActor func cancelFoldPaintTree(_ host: SessionView, _ layer: CALayer) {{ FoldHost.attached(to: host)?.cancelPaintTree(layer) }}\n\
             @MainActor func captureFoldPaint(_ view: SessionView, enabled: Bool) {{ FoldHost.attached(to: view)?.capturePaint(for: view, enabled: enabled, views: view.views, layers: {capture_layers}) }}\n\
             @MainActor func applyFoldLayout(_ view: SessionView, enabled: Bool, frames: [UInt32], replaced: Set<UInt32>, layout: () -> Void) {{\n\
               guard let host = FoldHost.attached(to: view) else {{ return layout() }}\n\
               host.applyLayout(view, enabled: enabled, replaced: replaced, layout: layout, viewForNode: {{ view.views[$0] }}{height_policy}) {{\n\
                 {paint_layers}\n\
               }}\n\
             }}\n"
        );
        if self.gestures {
            let _ = write!(
                out,
                "@MainActor func syncFoldGestureDrag(_ session: GestureSessionHost, _ recognizer: ExactGestureBridge, height: CGFloat) {{\n\
                   guard let host = session.sessionView, let node = UInt32(exactly: recognizer.nodeId) else {{ return }}\n\
                   let active = height.isFinite && height >= 0 && (recognizer.state == .began || recognizer.state == .changed)\n\
                   FoldHost.attached(to: host)?.syncVerticalDrag(recognizer: recognizer, node: node, view: recognizer.view, active: active, paint: {paint_lookup})\n\
                 }}\n\
                 @MainActor func cancelFoldGestureHeight(_ session: GestureSessionHost, _ view: UIView, _ paint: CALayer?) {{\n\
                   guard let host = session.sessionView, let fold = FoldHost.attached(to: host) else {{ return }}\n\
                   fold.cancelFoldAnimations(on: view.layer, verticalOnly: true)\n\
                   if let paint {{ fold.cancelFoldAnimations(on: paint, verticalOnly: true) }}\n\
                 }}\n\
                 @MainActor func clearFoldGestureDrag(_ session: GestureSessionHost, _ recognizer: AnyObject) {{\n\
                   guard let host = session.sessionView else {{ return }}\n\
                   FoldHost.attached(to: host)?.syncVerticalDrag(recognizer: recognizer, node: 0, view: nil, active: false, paint: nil)\n\
                 }}\n\
                 @MainActor func syncFoldHeightDrag(_ recognizer: ExactHeightDrag, node: UInt32, view: UIView?, active: Bool) {{\n\
                   guard let host = recognizer.session?.sessionView else {{ return }}\n\
                   FoldHost.attached(to: host)?.syncVerticalDrag(recognizer: recognizer, node: node, view: view, active: active, paint: active ? {paint_lookup} : nil)\n\
                 }}\n"
            );
        }
    }

    /// The keyboard makes the page shorter.
    pub(in super::super) fn keyboard_host(&self) -> bool {
        self.field || self.fold_env || self.native_views || self.canvas_keyboard
    }

    pub(super) fn emit_viewport_hooks(&self, out: &mut String) {
        if self.fold_env {
            self.emit_fold_hooks_body(out);
        }
        if self.keyboard_host() {
            swift_sources! { out;
                self.field && self.scroll && self.viewport => [r#"@MainActor func prepareEditorReveal(_ owner: SessionView, _ scroll: UIScrollView, _ previous: CGFloat?, _ clearance: CGFloat) -> (() -> Void)? {
  KeyboardHost.prepareCaretReveal(in: scroll, owner: owner, previous: previous, clearance: clearance)
}
"#];
                self.keyboard_geometry => [r#"@MainActor func prepareKeyboardHost(_ screen: ScreenController) {
  KeyboardHost.ensure(on: screen) { view in
    guard let session = view.session else { return }
    let result = exact_session_keyboard_settled(session, FoldHost.sampleKeyboardHeight(of: view))
    if result > 0 { view.take() }
    if result < 0 { view.refuse(view.sessionError()) }
  }
}
"#]
                    else "@MainActor @inline(__always) func prepareKeyboardHost(_ screen: ScreenController) { KeyboardHost.ensure(on: screen) }\n";
            }
            out.push_str(
                "@MainActor @inline(__always) func recordKeyboardLayout(_ screen: ScreenController, _ base: CGRect, _ minY: CGFloat?) { KeyboardHost.recordLayout(on: screen, base: base, minY: minY)\n",
            );
            out.when(
                self.owner.keyboard_tracking,
                "  if KeyboardEdges.update(screen.view) { keyboardGuideMoved(screen) }\n",
            );
            out.push_str(
                "}\n\
                 @MainActor @inline(__always) func observedKeyboardOverlap(_ host: UIView) -> CGRect? { KeyboardHost.overlapRect(in: host) }\n",
            );
        }
    }
}

pub const SCROLL_EDGE_HOOKS: &str = "\
@MainActor @inline(__always) func scrollEdgeFaceHook(_ view: SessionView, _ id: UInt32) { ScrollEdgeHost.sync(id, on: view) }\n\
@MainActor @inline(__always) func retireScrollEdgeHook(_ view: SessionView, _ id: UInt32, _ child: UIView?, _ departing: Bool) { ScrollEdgeHost.attached(to: view)?.retire(id, child, keepingDisplay: departing) }\n\
@MainActor @inline(__always) func resetRecycledScrollEdge(_ view: SessionView, _ id: UInt32, _ child: UIView) { ScrollEdgeHost.attached(to: view)?.resetRecycled(id, child) }\n\
@MainActor @inline(__always) func closeScrollEdgeHost(_ view: SessionView) { ScrollEdgeHost.detach(from: view) }\n";

pub(crate) fn attach_effect_hosts(
    hooks: &mut super::SwiftHooks,
    plan: &exact_plan::Plan,
    canvas: bool,
    reloadable: bool,
    sources: &mut Vec<PathBuf>,
) {
    let enabled = |uses: fn(&exact_plan::Plan) -> bool| !canvas && (reloadable || uses(plan));
    if enabled(exact_core_plan::uses_text_selection) {
        if reloadable || exact_core_plan::uses_selectable_paragraph(plan, AdmissionHost::UIKit) {
            sources.swift(hooks.tier2_text, "selection/MeasuredParagraph");
            let links = reloadable
                || exact_core_plan::presentation::uses_paragraph_links(plan, AdmissionHost::UIKit);
            let file = super::swift(links, "ParagraphLinks", "NoParagraphLinks");
            sources.group(
                "selection",
                &["ParagraphStorage", "SelectableParagraph", file],
            );
            let undo = reloadable || crate::selection::undo_button(plan);
            sources.swift(undo, "selection/ParagraphUndo");
            sources.swift(exact_core_plan::atom_faces(plan), "selection/AtomCopy");
            sources.swift(
                exact_core_plan::atom_press(plan),
                "selection/PressParagraph",
            );
        }
        if reloadable || exact_core_plan::uses_selection_group(plan, true) {
            hooks.selected_labels = true;
            sources.group("swift", &["TextSelection", "TextSelectionLayout"]);
        }
    }
    if enabled(exact_core_link::plan_uses_gradient) {
        sources.group("gradient", &["NativeGradient", "UIKitGradient"]);
    }
    if reloadable || exact_core_link::plan_uses_border_patterns(plan) {
        sources.push(crate::root().join(BORDER_PATTERNS));
    }
    if reloadable {
        hooks.vector_colours = crate::build::system_colours::all();
    } else if !canvas {
        hooks.vector_colours = exact_vector::uikit_system_colors(plan);
    }
    hooks.vector_motion = enabled(exact_vector::uikit_moves);
    hooks.vector_loops =
        enabled(|plan| exact_vector::has_loops(plan, exact_vector::Catalogue::Uikit));
    if !canvas && reloadable {
        hooks.background_colours = crate::build::system_colours::all();
    } else if !canvas {
        hooks.background_colours = exact_core_link::system_backgrounds(plan);
    }
    let background = !hooks.background_colours.is_empty();
    sources.swift(background, "accent/SystemBackground");
    let accent = enabled(exact_core_link::plan_paints_accent);
    sources.swift(accent, "accent/AccentPaint");
    let moves = enabled(exact_core_link::accent_follows_dial);
    sources.swift(moves, "accent/WindowAccent");
    hooks.alpha_shadow = enabled(exact_core_link::plan_uses_alpha_shadow);
    hooks.box_shadow = hooks.alpha_shadow || enabled(exact_core_link::plan_uses_box_shadow);
    hooks.transform = !canvas && (reloadable || hooks.uses_transform);
    hooks.scroll_edge = enabled(exact_core_link::plan_uses_scroll_edge);
    sources.swift(hooks.box_shadow, "shadow/BoxShadowHost");
    sources.swift(hooks.alpha_shadow, "shadow/AlphaShadows");
    sources.swift(hooks.transform, "transform/TransformHost");
    sources.swift(
        hooks.transform && enabled(selection::shared_labels),
        "transform/SharedLabels",
    );
    let timing = hooks.transform || hooks.vector_motion;
    sources.swift(timing, "transform/TransitionTiming");
    sources.swift(hooks.vector_motion, "vectors/Timing");
    sources.swift(hooks.scroll_edge, "scroll-edge/ScrollEdgeHost");
}

#[cfg(test)]
#[path = "geometry_tests.rs"]
mod geometry_tests;
