// apple/tool/src/build/window_hooks.rs
#include "ios-links.h"
#include "../../engine/number.h"

static struct slice identifier(struct detent stop, uint32_t route, size_t declared) {
    if (stop.kind == DETENT_MEDIUM)
        return TEXT(".medium");
    if (stop.kind == DETENT_LARGE)
        return TEXT(".large");
    const char *unit = stop.kind == DETENT_FIT ? "fit" : stop.kind == DETENT_PERCENT ? "pct" : "pt";
    return format(".init(\"exact.route.{}.{}.{}\")", route, unit, declared);
}

static struct slice scientific(double n) {
    if (!n)
        return TEXT("0e0");
    int point;
    struct slice digits = format("{}", shortest_digits(n, false, &point));
    struct builder out = {};
    put_byte(&out, digits.at[0]);
    if (digits.length > 1) {
        put_byte(&out, '.');
        put(&out, slice_from(digits, 1));
    }
    put_format(&out, "e{}", point - 1);
    return built(&out);
}

static struct slice swift_detent(struct size_detent_pair stop, uint32_t route) {
    struct slice id = identifier(stop.second, route, stop.first);
    if (stop.second.kind == DETENT_MEDIUM || stop.second.kind == DETENT_LARGE)
        return format("{}()", id);
    if (stop.second.kind == DETENT_FIT)
        return format("fittedRouteDetent(self, visit, {})", id);
    struct slice height = stop.second.kind == DETENT_PERCENT
        ? format("max(1, ctx.maximumDetentValue * CGFloat({}))", scientific(stop.second.percent / 100))
        : format("min(max(1, CGFloat({})), ctx.maximumDetentValue)", scientific(stop.second.points));
    return format(".custom(identifier: {}) {{ ctx in {} }}", id, height);
}

static void initial_detent(struct ios_links *h) {
    struct builder cases = {};
    const struct plan *plan = h->plan;
    for (uint32_t i = 0; i < plan->routes.count; i++) {
        struct size_detent_pair_list stops = detents_route_order(plan_sheet_stops(plan, &plan->routes.at[i]));
        if (stops.count < 2)
            continue;
        struct size_detent_pair first = stops.at[0];
        EACH (stop, stops)
            if (stop->first < first.first)
                first = *stop;
        if (first.first != stops.at[0].first)
            put_format(&cases, "  case {}: return {}\n", i + 1, identifier(first.second, i + 1, first.first));
    }
    if (built(&cases).length) {
        put(&h->out, TEXT("@MainActor func routeInitialDetent(_ view: SessionView, _ route: UInt32) -> "
                          "UISheetPresentationController.Detent.Identifier? {\n  switch route {\n"));
        put(&h->out, built(&cases));
        put(&h->out, TEXT("  default: return nil\n  }\n}\n"));
    }
}

static void requested_stops(struct ios_links *h) {
    struct builder *b = &h->out;
    put(b, TEXT("@MainActor func requestedSheetStop(_ view: SessionView, _ root: ExactSceneEntry) -> UISheetPresentationController.Detent.Identifier? {\n"
                "  guard let row: ExactSceneChrome = view.snapshot?.row(root.node, .chrome), row.selected_detent > 0 else { return nil }\n"
                "  let ids: [UISheetPresentationController.Detent.Identifier]\n"
                "  switch root.route {\n"));
    for (uint32_t i = 0; i < h->plan->routes.count; i++) {
        struct slice_list words = plan_sheet_stops(h->plan, &h->plan->routes.at[i]);
        struct slice_list ids = {};
        for (uint32_t j = 0; j < words.count; j++) {
            struct detent_option stop = detent_parse(words.at[j]);
            if (!stop.some)
                break;
            PUSH(&ids, identifier(stop.value, i + 1, j));
        }
        if (ids.count && ids.count == words.count)
            put_format(b, "  case {}: ids = [{}]\n", i + 1, slice_join(ids, TEXT(", ")));
    }
    put(b, TEXT("  default: return nil\n"
                "  }\n"
                "  let index = Int(row.selected_detent) - 1\n"
                "  return ids.indices.contains(index) ? ids[index] : nil\n"
                "}\n"));
}

static void sheet_options(struct ios_links *h, bool live) {
    struct builder *b = &h->out;
    const struct plan *plan = h->plan;
    if (h->selected_stop && !live)
        requested_stops(h);
    if (h->selected_stop || h->route_grabber) {
        put(b, TEXT("@MainActor func pendingSheetStops(_ view: SessionView, _ revision: Revision) -> ((SessionView) -> Void)? {\n"
                    "  guard !revision.chrome.isEmpty, !view.modals.navigation.isEmpty else { return nil }\n"
                    "  let changes = revision.chrome.compactMap { row -> (node: UInt32, stop: Bool, grabber: Bool)? in\n"
                    "    guard let old: ExactSceneChrome = view.snapshot?.row(row.node, .chrome) else { return nil }\n"
                    "    let stop = row.selected_detent != 0 &&\n"
                    "      (old.selected_detent != row.selected_detent || old.detent_request != row.detent_request)\n"
                    "    let grabber = old.sheet_grabber != row.sheet_grabber\n"
                    "    return stop || grabber ? (row.node, stop, grabber) : nil\n"
                    "  }\n"
                    "  guard !changes.isEmpty else { return nil }\n"
                    "  return { view in\n"
                    "    for item in view.modalEntryGroups() {\n"
                    "      guard let root = item.entries.first, let change = changes.first(where: { $0.node == root.node }),\n"
                    "        view.routeDetents[root.route] == nil, let nav = view.modals.navigation[item.group],\n"
                    "        !nav.isBeingDismissed, let sheet = nav.sheetPresentationController else { continue }\n"));
        if (h->route_grabber)
            put(b, TEXT("      if change.grabber { applyRouteGrabber(view, root, sheet, initial: false) }\n"));
        if (h->selected_stop)
            put(b, TEXT("      if change.stop, let id = requestedSheetStop(view, root), id != sheet.selectedDetentIdentifier {\n"
                        "        sheet.animateChanges { sheet.selectedDetentIdentifier = id }\n"
                        "        view.scheduleModalBoundsSync()\n"
                        "      }\n"));
        put(b, TEXT("    }\n  }\n}\n"));
    }
    if (!h->window_host || (!plan->route_sheet_options.count && !h->route_grabber))
        return;
    if (h->route_grabber)
        put(b, TEXT("@MainActor private func applyRouteGrabber(\n"
                    "  _ view: SessionView, _ root: ExactSceneEntry, _ sheet: UISheetPresentationController, initial: Bool\n"
                    ") {\n"
                    "  guard let row: ExactSceneChrome = view.snapshot?.row(root.node, .chrome),\n"
                    "    !initial || row.sheet_grabber != 0 else { return }\n"
                    "  let visible = row.sheet_grabber == 1 || (row.sheet_grabber == 0 && sheet.detents.count > 1)\n"
                    "  if sheet.prefersGrabberVisible != visible { sheet.prefersGrabberVisible = visible }\n"
                    "}\n"));
    put(b, TEXT("@MainActor func routeSheetOptions(_ view: SessionView, _ root: ExactSceneEntry, _ sheet: UISheetPresentationController) {\n"));
    if (h->route_grabber)
        put(b, TEXT("  applyRouteGrabber(view, root, sheet, initial: true)\n"));
    bool interaction = live;
    if (live) {
        put(b, TEXT("  loadedRoutes(view)?.apply(root.route, to: sheet)\n}\n"));
    } else if (!plan->route_sheet_options.count) {
        put(b, TEXT("}\n"));
    } else {
        put(b, TEXT("  switch root.route {\n"));
        EACH (o, plan->route_sheet_options) {
            put_format(b, "  case {}:\n", o->route + 1);
            if (o->edge_attached)
                put(b, TEXT("    sheet.prefersEdgeAttachedInCompactHeight = true\n"));
            struct bool_option expand = route_sheet_options_row_scroll_expands(o);
            if (expand.some)
                put_format(b, "    sheet.prefersScrollingExpandsWhenScrolledToEdge = {}\n", expand.value);
            struct bool_option follows = route_sheet_options_row_width_follows(o);
            if (follows.some)
                put_format(b, "    sheet.widthFollowsPreferredContentSizeWhenEdgeAttached = {}\n", follows.value);
            struct slice word = plan_str(plan, o->undimmed);
            struct size_option index = plan_sheet_stop(plan, &plan->routes.at[o->route], word);
            struct detent_option stop = detent_parse(word);
            if (index.some && stop.some) {
                interaction = true;
                put_format(b, "    sheet.largestUndimmedDetentIdentifier = {}\n",
                           identifier(stop.value, o->route + 1, index.value));
            }
        }
        put(b, TEXT("  default: break\n  }\n}\n"));
    }
    if (interaction)
        put(b, TEXT("@MainActor func reportSheetInteraction(_ view: SessionView, _ root: ExactSceneEntry, _ sheet: UISheetPresentationController) -> Int32 {\n"
                    "  guard let limit = sheet.largestUndimmedDetentIdentifier,\n"
                    "    let generation = view.snapshot?.node(root.node)?.generation, let session = view.session\n"
                    "  else { return 0 }\n"
                    "  let stops = sheet.detents.map(\\.identifier)\n"
                    "  let selected = sheet.selectedDetentIdentifier ?? stops.first\n"
                    "  let live = stops.firstIndex(of: limit).flatMap { last in\n"
                    "    selected.flatMap { stops.firstIndex(of: $0) }.map { $0 <= last }\n"
                    "  } ?? false\n"
                    "  if root.presenterLive == live { return 0 }\n"
                    "  return exact_session_set_sheet_interaction(session, root.visit, ExactContentOwnerId(node: root.node, generation: generation), live)\n"
                    "}\n"));
}

bool ios_route_hooks(struct ios_links *h) {
    struct builder *b = &h->out;
    bool live = h->window_host && h->owner.reloadable;
    bool height = live;
    if (live) {
        TRY(ios_include(h, "swift/LoadedRoutes.swift"));
    } else if (h->window_host) {
        struct u32_bool_f64_option_triple_list sizes = plan_sheet_sizes(h->plan);
        if (sizes.count) {
            put(b, TEXT("@MainActor func configureRouteSheet(_ view: SessionView, _ route: UInt32, "
                        "_ nav: UINavigationController) {\n  switch route {\n"));
            EACH (size, sizes) {
                put_format(b, "  case {}: nav.modalPresentationStyle = .{}\n", size->first + 1,
                           size->second ? "formSheet" : "pageSheet");
                if (size->third.some) {
                    height = true;
                    put_format(b, "    nav.preferredContentSize = CGSize(width: {:?}, height: view.bounds.height)\n",
                               size->third.value);
                }
            }
            put(b, TEXT("  default: nav.modalPresentationStyle = .automatic\n  }\n}\n"));
        }
        initial_detent(h);
    }
    if (height)
        put(b, TEXT("@MainActor func updateFormSheetHeights(_ view: SessionView) {\n"
                    "  let height = view.bounds.height\n"
                    "  guard height > 0 else { return }\n"
                    "  for nav in view.modals.navigation.values where nav.modalPresentationStyle == .formSheet {\n"
                    "    let size = nav.preferredContentSize\n"
                    "    if size.width > 0 && size.height != height {\n"
                    "      nav.preferredContentSize.height = height\n"
                    "    }\n"
                    "  }\n"
                    "}\n"));
    sheet_options(h, live);
    return true;
}

static void method(struct ios_links *h, bool selected, const char *signature, const char *body,
                   const char *fallback) {
    if (selected)
        ios_method(h, "", signature, body);
    else
        ios_fallback(h, signature, fallback);
}

static void declared_detents(struct ios_links *h) {
    const char *signature = "declaredRouteDetents(_ route: UInt32, visit: UInt64) -> "
                            "[UISheetPresentationController.Detent]?";
    if (h->window_host && h->owner.reloadable) {
        ios_method(h, "", signature, "loadedRoutes(self)?.detents(self, route, visit)");
        return;
    }
    struct builder cases = {};
    if (h->window_host) {
        for (uint32_t i = 0; i < h->plan->routes.count; i++) {
            struct slice_list words = plan_sheet_stops(h->plan, &h->plan->routes.at[i]);
            struct slice_list stops = {};
            EACH (stop, detents_route_order(words))
                PUSH(&stops, swift_detent(*stop, i + 1));
            if (stops.count)
                put_format(&cases, "    case {}: return [{}]\n", i + 1, slice_join(stops, TEXT(", ")));
        }
    }
    if (built(&cases).length)
        put_format(&h->out, "  func {} {{\n    switch route {{\n{}    default: return nil\n    }}\n  }}\n",
                   signature, built(&cases));
    else
        ios_fallback(h, signature, "nil");
}

bool ios_session_hooks(struct ios_links *h) {
    struct builder *b = &h->out;
    bool activity = h->window_host && !h->account_view;
    bool scenes = h->window_host && h->account_windows;
    declared_detents(h);
    if (activity)
        put(b, TEXT("  private func ensureWindowHost() -> WindowHost { if let h = windowHost as? WindowHost { return h }; let h = WindowHost(); windowHost = h; return h }\n"));
    method(h, activity, "publishWindowActivity()", "ensureWindowHost().publishActivity(self)", "");
    method(h, activity || scenes, "drainWindowIntents()",
           scenes ? "AccountScenes.open(askedBy: self)" : "ensureWindowHost().drainIntents(self)", "");
    method(h, activity, "syncWindowAuthFence()", "ensureWindowHost().syncAuthFence(self)", "");
    method(h, activity, "exportWindowRestorationActivity() -> NSUserActivity?",
           "ensureWindowHost().exportRestorationActivity(self)", "nil");
    method(h, activity, "restoreWindowActivity(_ activity: NSUserActivity) -> Bool",
           "ensureWindowHost().restoreActivity(self, activity)", "false");
    method(h, activity, "isWindowAtURL(_ url: String) -> Bool", "ensureWindowHost().committedWebpageURL == url", "false");
    bool split = h->window_host && h->route_split;
    const char *widths = "routeSplitWidths() -> [UInt32: (width: CGFloat, min: CGFloat, max: CGFloat)]";
    if (split) {
        struct slice_list entries = {};
        EACH (s, h->plan->route_splits)
            PUSH(&entries, format("{}: (width: {}, min: {}, max: {})", s->route + 1, s->width, s->min_pane, s->max_pane));
        put_format(b, "  func {} {{ [{}] }}\n", widths, entries.count ? slice_join(entries, TEXT(", ")) : TEXT(":"));
        put(b, TEXT("  private func ensureSplitHost() -> SplitHost { if let h = splitHost as? SplitHost { return h }; let h = SplitHost(); splitHost = h; return h }\n"));
    } else
        ios_fallback(h, widths, "[:]");
    method(h, split, "syncSplitColumns(_ outlet: UInt32, _ entries: [ExactSceneEntry], animatePush: Bool, _ build: (ExactSceneEntry) -> UIViewController, _ makeNav: (UInt32) -> UINavigationController) -> Bool",
           "ensureSplitHost().syncColumns(self, outlet: outlet, entries: entries, animatePush: animatePush, buildController: build, makeNavController: makeNav)", "false");
    method(h, split, "splitColumnCount(_ outlet: UInt32) -> Int",
           "(splitHost as? SplitHost)?.columnCount(outlet: outlet) ?? 0", "0");
    method(h, split, "layoutSplitColumns(_ outlet: UInt32)",
           "(splitHost as? SplitHost)?.layoutColumns(self, outlet: outlet)", "");
    method(h, split, "splitColumnNavs() -> [UINavigationController]",
           "(splitHost as? SplitHost)?.allSecondaryNavs() ?? []", "[]");
    method(h, split, "splitColumnOwner(_ nav: UINavigationController) -> (outlet: UInt32, column: UInt32)?",
           "(splitHost as? SplitHost)?.owner(of: nav)", "nil");
    method(h, split, "splitColumnNav(_ outlet: UInt32, _ column: UInt32) -> UINavigationController?",
           "(splitHost as? SplitHost)?.nav(outlet: outlet, column: column)", "nil");
    method(h, split, "teardownSplitColumns(_ outlet: UInt32)",
           "(splitHost as? SplitHost)?.teardownSecondaryColumns(outlet: outlet)", "");
    method(h, split, "disposeSplitHost()",
           "(splitHost as? SplitHost)?.dispose(); splitHost = nil", "");
    if (h->window_host && h->in_app_abi) {
        put_format(b, "  func createSessionInApp(_ app: UnsafeMutableRawPointer, _ id: UInt64, _ primary: Bool, _ rooted: Bool, _ w: Float, _ h: Float, _ font: Float, _ openAtCreation: Bool) -> UnsafeMutableRawPointer? {{\n"
                      "    let box = Unmanaged.passRetained(WeakSessionBox(self)).toOpaque()\n"
                      "    let made = exact_session_{}(app, id, primary, rooted, w, h, font, {}, {}, nil, 0, box, exactWakeSessionBox, exactDropSessionBox)\n"
                      "    {}return made\n"
                      "  }}\n",
                   h->in_app_styled ? "create_styled_in_app" : "create_in_app",
                   h->in_app_styled ? "measureStyledText" : "measureText",
                   h->resident ? "appLinks()" : "appLinks(openAtCreation)",
                   h->resident ? "" : "if let made { keepTurnRecords(made) }; ");
    } else
        put(b, TEXT("  @inline(__always) func createSessionInApp(_ app: UnsafeMutableRawPointer, _ id: UInt64, _ primary: Bool, _ rooted: Bool, _ w: Float, _ h: Float, _ font: Float, _ openAtCreation: Bool) -> UnsafeMutableRawPointer? { nil }\n"));
    return true;
}

bool ios_app_hooks(struct ios_links *h, bool delivery, bool carrier) {
    struct builder *b = &h->out;
    put(b, TEXT("final class WeakSessionBox {\n"
                "  weak var view: SessionView?\n"
                "  init(_ view: SessionView) { self.view = view }\n"
                "}\n"
                "func exactWakeSessionBox(_ ctx: UnsafeMutableRawPointer?) {\n"
                "  guard let ctx else { return }\n"
                "  let box = Unmanaged<WeakSessionBox>.fromOpaque(ctx).takeUnretainedValue()\n"
                "  DispatchQueue.main.async { box.view?.syncWindowAuthFence() }\n"
                "}\n"
                "func exactDropSessionBox(_ ctx: UnsafeMutableRawPointer?) {\n"
                "  guard let ctx else { return }\n"
                "  Unmanaged<WeakSessionBox>.fromOpaque(ctx).release()\n"
                "}\n"));
    if (delivery) {
        TRY(ios_include(h, "delivery/swift/WindowDelivery.swift"));
        if (carrier)
            TRY(ios_include(h, "delivery/swift/WindowCarrierRelease.swift"));
        else
            put(b, TEXT("\n"
                        "private struct WindowRelease {\n"
                        "  let plan: Data\n"
                        "  init?(_ delegate: AppDelegate) {\n"
                        "    guard let data = DeliveryHost.loadPlan(attachedTo: delegate) else { return nil }\n"
                        "    plan = data\n"
                        "  }\n"
                        "}\n"));
    }
    put_format(b, "@MainActor\n"
                  "func ensureSharedExactApp(_ delegate: AppDelegate, _ slot: inout UnsafeMutableRawPointer?) -> UnsafeMutableRawPointer? {{\n"
                  "  if let existing = slot {{ return existing }}\n"
                  "  guard let data = try? {}loadBundledPlan() else {{ return nil }}\n"
                  "  let created = data.withUnsafeBytes {{ exact_app_create($0.bindMemory(to: UInt8.self).baseAddress, $0.count) }}\n"
                  "  slot = created\n"
                  "  return created\n"
                  "}}\n"
                  "func destroySharedExactApp(_ delegate: AppDelegate, _ slot: inout UnsafeMutableRawPointer?) {{\n"
                  "  if let existing = slot {{ exact_app_destroy(existing) }}\n"
                  "{}  slot = nil\n"
                  "}}\n",
               delivery ? "WindowDelivery.selected(for: delegate).plan ?? " : "",
               delivery ? "  DeliveryHost.detach(from: delegate)\n" : "");
    return true;
}
