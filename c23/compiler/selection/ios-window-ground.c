// apple/tool/src/build/window_hooks.rs
#include "ios-links.h"

struct slice ios_fits_route(struct ios_links *h, const char *host) {
    if (h->window_host && h->owner.reloadable)
        return format("loadedRoutes({})?.fitted.contains(entry.route) == true", host);
    struct slice_list routes = {};
    for (uint32_t i = 0; i < h->plan->routes.count; i++) {
        struct slice_list stops = plan_sheet_stops(h->plan, &h->plan->routes.at[i]);
        if (slice_list_has(stops, TEXT("fit-content")))
            PUSH(&routes, format("{}", i + 1));
    }
    if (!routes.count)
        return (struct slice){};
    return format("([{}] as [UInt32]).contains(entry.route)", slice_join(routes, TEXT(", ")));
}

static void stack_ground(struct ios_links *h) {
    struct builder *out = &h->out;
    put_text(out,
             "/// The colour of the page that a stack shows. The window has it where the stack ends at the safe area.\n"
             "@MainActor func stackGround(_ host: SessionView) -> UIColor? {\n"
             "  guard let outlet = host.viewportOutlet, let nav = host.navigation[outlet],\n"
             "    nav.view.isDescendant(of: host),\n"
             "    nav.view.convert(nav.view.bounds, to: host).insetBy(dx: -0.5, dy: -0.5).contains(host.bounds),\n"
             "    // A page has its colour before a push places it.\n"
             "    let fill = nav.topViewController?.viewIfLoaded?.backgroundColor,\n"
             "    fill != .clear, fill != .systemBackground\n"
             "  else { return nil }\n"
             "  return fill\n"
             "}\n"
             "/// Give the clock the contrast of a title. From iOS 27 UIKit does this for what is behind it.\n"
             "@MainActor func syncClock(_ screen: ScreenController, _ host: SessionView, over ground: UIColor?) {\n"
             "  if #available(iOS 27.0, *) { return }\n"
             "  var page = ground\n"
             "  // A bar at the top of the window has its own background behind the clock: an opaque one\n"
             "  // always, and before iOS 26 any bar over a scrolled page.\n"
             "  if host.convert(CGPoint.zero, to: nil).y <= 0 {\n"
             "    if #unavailable(iOS 26.0) { page = nil }\n");
    if (h->chrome_badges)
        put_text(out, "    let nav = host.viewportOutlet.flatMap { host.navigation[$0] }\n"
                      "    let node = nav?.topViewController?.viewIfLoaded?.tag ?? 0\n"
                      "    if host.chrome(UInt32(clamping: node))?.mode == 4 { page = nil }\n");
    put_text(out, "  }\n"
                  "  let traits = screen.traitCollection\n"
                  "  let hidden = page.flatMap { barInk($0, traits) } != nil\n"
                  "  screen.clock =\n"
                  "    !hidden ? .default : traits.userInterfaceStyle == .dark ? .darkContent : .lightContent\n"
                  "}\n");
}

static void route_ground(struct ios_links *h, const char *paint) {
    struct builder *out = &h->out;
    put_text(out, "@MainActor func routeGround(_ host: SessionView, _ id: UInt32) -> UIColor? {\n"
                  "  guard let entry = groundEntry(host, id), let placed = host.placement(id) else { return nil }\n"
                  "  let effect: ExactSceneEffect? = host.snapshot?.row(id, .effect)\n"
                  "  if let effect, effect.opacity < 1 { return nil }\n"
                  "  var area = host.entryContent(entry)\n"
                  "  if entry.modal_group != 0 {\n"
                  "    // A sheet can be taller than its page.\n"
                  "    area.size.height = 0\n"
                  "  } else if area.isEmpty, let outlet = host.snapshot?.node(entry.outlet)?.frame {\n"
                  "    area.size = outlet.size\n"
                  "  }\n");
    put_format(out, "  let paint = host.{} ?? host.views[id]?.layer ?? comingPaint(host, id)\n"
                    "  return pageGround(placed.1, paint, {}, in: area)\n}}\n",
               paint, h->colour_scopes ? "placed.0.traitCollection" : "host.traitCollection");
    put_text(out, "/// The paint of a page that has no box yet. UIKit reads the colour of its title as it attaches it.\n"
                  "@MainActor private func comingPaint(_ host: SessionView, _ id: UInt32) -> CALayer? {\n"
                  "  guard let scene = host.snapshot, let paint: ExactScenePaint = scene.row(id, .paint) "
                  "else { return nil }\n");
    if (h->colour_scopes)
        put_text(out, "  var traits: UITraitCollection?\n"
                      "  var at = Int64(id)\n"
                      "  while traits == nil, let node = UInt32(exactly: at) {\n"
                      "    let scope: ExactSceneColourScope? = scene.row(node, .colourscope)\n"
                      "    if let scope, scope.scheme != SceneScopeScheme.inherit.rawValue {\n"
                      "      traits = .init(userInterfaceStyle: scope.scheme == SceneScopeScheme.dark.rawValue "
                      "? .dark : .light)\n"
                      "    }\n"
                      "    at = scene.parent(node)\n"
                      "  }\n");
    else
        put_text(out, "  let traits: UITraitCollection? = nil\n");
    put_text(out, "  let layer = CALayer()\n"
                  "  layer.backgroundColor = host.packedColour(paint.background_light, paint.background_dark, "
                  "in: traits).cgColor\n"
                  "  layer.cornerRadius = paintRadii(paint).reduce(0) { max($0, $1.0, $1.1) }\n"
                  "  return layer\n"
                  "}\n");
}

static void ground_entry(struct ios_links *h, bool sheets) {
    struct builder *out = &h->out;
    put_text(out, "@MainActor func groundEntry(_ host: SessionView, _ id: UInt32) -> ExactSceneEntry? {\n"
                  "  guard let entry = host.entryByNode[id] else { return nil }\n");
    if (h->page_grounds)
        put_text(out, "  if entry.modal_group == 0 && entry.column != 3 {\n"
                      "    // UIKit's material shows through the page of a sidebar.\n"
                      "    let material = host.controllers[entry.visit]?.viewIfLoaded?.backgroundColor == .clear\n"
                      "    return material && host.splitColumnCount(entry.outlet) > 1 ? nil : entry\n"
                      "  }\n");
    if (sheets) {
        put_text(out, "  guard entry.modal_group != 0,\n"
                      "    let root = host.snapshot?.entries.first(where: { $0.modal_group == entry.modal_group }),\n"
                      "    root.presentation != ScenePresentation.fullscreen.rawValue,\n"
                      "    root.presentation != ScenePresentation.inspector.rawValue");
        struct slice fits = ios_fits_route(h, "host");
        if (fits.length)
            put_format(out, " || {}", fits);
        put_text(out, "\n  else { return nil }\n  return entry\n");
    } else
        put_text(out, "  return nil\n");
    put_text(out, "}\n");
}

bool ios_sheet_ground(struct ios_links *h) {
    bool sheets = h->window_host && h->modal_sheets;
    bool routes = sheets || h->page_grounds;
    if (!h->appearance || !(routes || h->alerts))
        return true;
    const char *paint = h->group_opacity ? "independentPaint(id)" : "layers[id]";
    struct builder *out = &h->out;
    TRY(ios_include(h, "swift/FitSheet.swift"));
    put_text(out, "@MainActor func paintFitSheet(_ host: SessionView, _ id: UInt32) {\n");
    if (h->alerts)
        put_format(out, "  if let content = host.dialogues.sheetContent(id), let root = host.views[id] {{\n"
                        "    return applyFitSheetGround(content, root.frame, host.{} ?? root.layer, "
                        "traits: root.traitCollection)\n  }}\n", paint);
    if (routes) {
        const char *base = h->grouped_rows
                               ? "(entry.modal_group == 0 ? nil : groupedSheetGround(host, id)) ?? .systemBackground"
                               : ".systemBackground";
        put_format(out, "  guard let entry = groundEntry(host, id), let page = host.controllers[entry.visit],\n"
                        "    let content = page.viewIfLoaded\n"
                        "  else {{ return }}\n"
                        "  applyPageGround(content, routeGround(host, id), base: {})\n", base);
        if (h->chrome_badges)
            put_text(out, "  host.refreshBarGround(page, id)\n");
    }
    put_text(out, "}\n");
    if (!routes)
        return true;
    if (h->page_grounds)
        stack_ground(h);
    route_ground(h, paint);
    ground_entry(h, sheets);
    if (h->page_grounds || h->chrome_badges)
        TRY(ios_include(h, "swift/BarInk.swift"));
    if (h->chrome_badges)
        TRY(ios_include(h, "swift/SheetBar.swift"));
    return true;
}
