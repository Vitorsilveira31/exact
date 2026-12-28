//! The colour of a page or a sheet behind its bars, for `Links.swift`.
use super::SwiftSource;
use std::fmt::Write;

/// Continue the surface of a dialog or a route through the sheet that shows it.
pub(super) fn emit_sheet_ground(out: &mut String, hooks: &super::SwiftHooks) {
    let sheets = hooks.window_host && hooks.modal_sheets;
    let routes = sheets || hooks.page_grounds;
    out.when(
        hooks.window_host && hooks.colour_scopes
            || hooks.appearance && routes && (hooks.page_grounds || hooks.chrome_badges),
        include_str!("../../../swift/BarInk.swift"),
    );
    return_if!(!hooks.appearance || !(routes || hooks.alerts));
    let paint = hooks.paint_layer();
    out.push_str(include_str!("../../../swift/FitSheet.swift"));
    out.push_str("@MainActor func paintFitSheet(_ host: SessionView, _ id: UInt32) {\n");
    if hooks.alerts {
        let _ = writeln!(
            out,
            r#"  if let content = host.dialogues.sheetContent(id), let root = host.views[id] {{
    return applyFitSheetGround(content, root.frame, host.{paint} ?? root.layer, traits: root.traitCollection)
  }}"#
        );
    }
    if routes {
        let base = super::swift(
            hooks.grouped_rows,
            "(entry.modal_group == 0 ? nil : groupedSheetGround(host, id)) ?? .systemBackground",
            ".systemBackground",
        );
        out.when(
            hooks.page_grounds,
            r"  // The component of an empty split pane is the child of its page.
  var id = id
  if host.entryByNode[id] == nil, let page = (host.snapshot?.parent(id)).flatMap(UInt32.init(exactly:)),
    let entry = host.entryByNode[page], entry.visit >> 63 == 1
  {
    id = page
  }
",
        );
        let _ = writeln!(
            out,
            r#"  guard let entry = groundEntry(host, id), let page = host.controllers[entry.visit],
    let content = page.viewIfLoaded
  else {{ return }}
  applyPageGround(content, routeGround(host, id), base: {base})"#
        );
        out.when(hooks.chrome_badges, "  host.refreshBarGround(page, id)\n");
    }
    out.push_str("}\n");
    return_if!(!routes);
    let (traits, scheme) = if hooks.colour_scopes {
        (
            "placed.0.traitCollection",
            r"  var traits: UITraitCollection?
  var at = Int64(id)
  while traits == nil, let node = UInt32(exactly: at) {
    let scope: ExactSceneColourScope? = scene.row(node, .colourscope)
    if let scope, scope.scheme != SceneScopeScheme.inherit.rawValue {
      traits = .init(userInterfaceStyle: scope.scheme == SceneScopeScheme.dark.rawValue ? .dark : .light)
    }
    at = scene.parent(node)
  }
",
        )
    } else {
        (
            "host.traitCollection",
            "  let traits: UITraitCollection? = nil\n",
        )
    };
    out.when(
        hooks.page_grounds,
        r"/// The colour of the page that a stack shows. The window has it where the stack ends at the safe area.
@MainActor func stackGround(_ host: SessionView) -> UIColor? {
  guard let outlet = host.viewportOutlet, let nav = host.navigation[outlet],
    nav.view.isDescendant(of: host),
    nav.view.convert(nav.view.bounds, to: host).insetBy(dx: -0.5, dy: -0.5).contains(host.bounds),
    // A page has its colour before a push places it.
    let fill = nav.topViewController?.viewIfLoaded?.backgroundColor,
    fill != .clear, fill != .systemBackground
  else { return nil }
  return fill
}
",
    );
    if hooks.page_grounds {
        let bar = super::swift(
            hooks.chrome_badges,
            r"    let nav = host.viewportOutlet.flatMap { host.navigation[$0] }
    let node = nav?.topViewController?.viewIfLoaded?.tag ?? 0
    if host.chrome(UInt32(clamping: node))?.mode == 4 { page = nil }
",
            "",
        );
        let _ = writeln!(
            out,
            r"/// Give the clock the contrast of a title. From iOS 27 UIKit does this for what is behind it.
@MainActor func syncClock(_ screen: ScreenController, _ host: SessionView, over ground: UIColor?) {{
  if #available(iOS 27.0, *) {{ return }}
  var page = ground
  // A bar at the top of the window has its own background behind the clock: an opaque one
  // always, and before iOS 26 any bar over a scrolled page.
  if host.convert(CGPoint.zero, to: nil).y <= 0 {{
    if #unavailable(iOS 26.0) {{ page = nil }}
{bar}  }}
  let traits = screen.traitCollection
  let hidden = page.flatMap {{ barInk($0, traits) }} != nil
  screen.clock =
    !hidden ? .default : traits.userInterfaceStyle == .dark ? .darkContent : .lightContent
}}"
        );
    }
    let _ = writeln!(
        out,
        r#"@MainActor func routeGround(_ host: SessionView, _ id: UInt32) -> UIColor? {{
  guard let entry = groundEntry(host, id) else {{ return nil }}
  // An empty split pane paints nothing itself.
  let id = entry.visit >> 63 == 1 ? host.snapshot?.children(id).first ?? id : id
  guard let placed = host.placement(id) else {{ return nil }}
  let effect: ExactSceneEffect? = host.snapshot?.row(id, .effect)
  if let effect, effect.opacity < 1 {{ return nil }}
  var area = host.entryContent(entry)
  if entry.modal_group != 0 {{
    // A sheet can be taller than its page.
    area.size.height = 0
  }} else if area.isEmpty, let outlet = host.snapshot?.node(entry.outlet)?.frame {{
    area.size = outlet.size
  }}
  let paint = host.{paint} ?? host.views[id]?.layer ?? comingPaint(host, id)
  return pageGround(placed.1, paint, {traits}, in: area)
}}
/// The paint of a page that has no box yet. UIKit reads the colour of its title as it attaches it.
@MainActor private func comingPaint(_ host: SessionView, _ id: UInt32) -> CALayer? {{
  guard let scene = host.snapshot, let paint: ExactScenePaint = scene.row(id, .paint) else {{ return nil }}
{scheme}  let layer = CALayer()
  layer.backgroundColor = host.packedColour(paint.background_light, paint.background_dark, in: traits).cgColor
  layer.cornerRadius = paintRadii(paint).reduce(0) {{ max($0, $1.0, $1.1) }}
  return layer
}}
@MainActor func groundEntry(_ host: SessionView, _ id: UInt32) -> ExactSceneEntry? {{
  guard let entry = host.entryByNode[id] else {{ return nil }}"#
    );
    out.when(
        hooks.page_grounds,
        r"  if entry.modal_group == 0 && entry.column != 3 {
    // UIKit's material shows through the page of a sidebar.
    let material = host.controllers[entry.visit]?.viewIfLoaded?.backgroundColor == .clear
    return material && host.splitColumnCount(entry.outlet) > 1 ? nil : entry
  }
",
    );
    if sheets {
        // The first page of a group says how UIKit presents it. The others are pushed in it.
        let fitted = super::window_hooks::fits_route(hooks, "host")
            .map_or(String::new(), |fits| format!(" || {fits}"));
        let _ = writeln!(
            out,
            r#"  guard entry.modal_group != 0,
    let root = host.snapshot?.entries.first(where: {{ $0.modal_group == entry.modal_group }}),
    root.presentation != ScenePresentation.fullscreen.rawValue,
    root.presentation != ScenePresentation.inspector.rawValue{fitted}
  else {{ return nil }}
  return entry"#
        );
    } else {
        out.push_str("  return nil\n");
    }
    out.push_str("}\n");
    out.when(
        hooks.chrome_badges,
        include_str!("../../../swift/SheetBar.swift"),
    );
}
