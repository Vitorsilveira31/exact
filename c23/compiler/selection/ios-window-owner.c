// apple/tool/src/build/window_hooks.rs, emit_owner_hooks
#include "ios-links.h"

static void reader(struct builder *b, const char *name, const char *value) {
    put_format(b, "@MainActor func {}(_ view: SessionView) -> Bool {{ {} }}\n", name, value);
}

static void inset(struct ios_links *h, const char *name, const char *field, bool fixed) {
    if (h->window_host && h->owner.reloadable)
        put_format(&h->out, "@MainActor func {}(_ view: SessionView) -> Bool {{ loadedRoutes(view)?.insets.{} == true }}\n",
                   name, field);
    else
        reader(&h->out, name, fixed ? "true" : "false");
}

static bool margin_hooks(struct ios_links *h, bool universal) {
    struct builder *b = &h->out;
    struct ios_owner p = h->owner;
    bool reloaded = h->native_hints && universal;
    if (h->window_host && (p.controller_margins || reloaded))
        TRY(ios_include(h, "swift/ControllerMargins.swift"));
    if (p.view_margins || reloaded)
        TRY(ios_include(h, "swift/ViewMargins.swift"));
    if (p.view_geometry && !h->canvas)
        TRY(ios_include(h, "swift/ViewGeometry.swift"));
    if (p.keyboard_tracking)
        TRY(ios_include(h, "keyboard/KeyboardEdges.swift"));
    if (p.keyboard_guide) {
        put_text(b, "@MainActor func followsKeyboardGuide(_ screen: ScreenController) -> Bool { true }\n"
                    "@MainActor func readKeyboardGuide(_ view: UIView, _ band: inout ExactNativeBand) {\n"
                    "  guard let (kind, frame) = KeyboardHost.keyboardGuide(in: view) else { return }\n"
                    "  band.available = 1\n"
                    "  band.keyboard_kind = kind\n"
                    "  band.keyboard_frame = ExactSegmentRect(\n"
                    "    x: Float(frame.minX), y: Float(frame.minY),\n"
                    "    width: Float(frame.width), height: Float(frame.height))\n");
        if (p.keyboard_tracking)
            put_text(b, "  KeyboardEdges.read(view, into: &band)\n");
        put_text(b, "}\n"
                    "@MainActor func keyboardGuideMoved(_ screen: ScreenController) {\n"
                    "  for view in screen.sessions {\n"
                    "    view.scheduleViewportUpdate()\n");
        if (h->window_host)
            put_text(b, "    refreshMountedOwners(view)\n");
        put_text(b, "  }\n}\n");
    }
    bool vertical = p.vertical_bar || p.bar_width;
    bool band = p.insets.reserved || vertical || p.sidebar || p.keyboard_guide;
    if (p.reloadable || p.chain || band) {
        inset(h, "wantsReserved", "reserved", p.insets.reserved);
        if (p.reloadable)
            put_text(b, "@MainActor func readsNativeHierarchy(_ view: SessionView, routed: Bool = false) -> Bool {\n"
                        "  guard let session = view.session else { return false }\n"
                        "  return exact_session_reads_native_hierarchy(session, routed)\n"
                        "}\n");
        else
            reader(b, "readsNativeHierarchy", p.chain ? "true" : "false");
        put_format(b, "let readsOwnerBand = {}\nlet readsVerticalBarEdge = {}\n", band, vertical);
    }
    if (!h->chrome_badges)
        put_text(b, "@MainActor @inline(__always) func projectChromeBadge(_ host: SessionView, _ id: UInt32, _ item: UIBarButtonItem) {}\n"
                    "@MainActor @inline(__always) func refreshChromeBadges(_ host: SessionView, _ touched: Set<UInt32>?, _ ancestors: Set<UInt32>?) {}\n");
    if (p.scroll_indicators || (universal && h->scroll))
        put_text(b, "@MainActor func applyScrollIndicators(_ view: UIView, _ node: ExactSceneNode) {\n"
                    "  guard node.flags & SceneFlag.scrolls != 0, let scroll = view as? UIScrollView else { return }\n"
                    "  let visible = node.flags & SceneFlag.scrollbarHidden == 0\n"
                    "  if scroll.showsVerticalScrollIndicator != visible { scroll.showsVerticalScrollIndicator = visible }\n"
                    "  if scroll.showsHorizontalScrollIndicator != visible { scroll.showsHorizontalScrollIndicator = visible }\n"
                    "}\n");
    else
        put_text(b, "@inline(__always) func applyScrollIndicators(_ view: UIView, _ node: ExactSceneNode) {}\n");
    return true;
}

static bool link_hooks(struct ios_links *h) {
    bool drag = h->hrefs && h->drag_links;
    struct builder *b = &h->out;
    if (h->hrefs && (h->drag_links || h->spring_links))
        TRY(ios_include(h, "swift/LinkHit.swift"));
    if (h->hrefs && (h->drag_links || h->menu_interactions))
        TRY(ios_include(h, "swift/LinkPreview.swift"));
    if (drag) {
        TRY(ios_include(h, "motion/LocalTransfer.swift"));
        TRY(ios_include(h, "swift/LinkOffer.swift"));
        TRY(ios_include(h, "swift/DragLinks.swift"));
    } else
        put_text(b, "@inline(__always) func bindDragLink(_ host: SessionView, _ view: UIView, _ node: ExactSceneNode?) {}\n");
    if (h->menu_interactions && !drag)
        put_text(b, "@inline(__always) func linkLiftParameters(_ scene: Snapshot, _ id: UInt32, _ view: UIView) -> UIPreviewParameters? { nil }\n");
    if (h->hrefs && h->local_drops) {
        TRY(ios_include(h, "motion/LocalDrop.swift"));
        TRY(ios_include(h, "motion/DropLinks.swift"));
    } else
        put_text(b, "@inline(__always) func bindLinkDestination(_ host: SessionView, _ view: UIView) {}\n");
    if (h->hrefs && h->spring_links)
        TRY(ios_include(h, "swift/SpringLinks.swift"));
    else
        put_text(b, "@inline(__always) func bindSpringLink(_ host: SessionView, _ view: UIView, _ node: ExactSceneNode?) {}\n");
    return true;
}

static bool panes(struct ios_links *h, bool arranged) {
    struct builder *b = &h->out;
    bool route_bar = h->window_host && h->owner.route_bar;
    bool detail = h->header_search && h->owner.search_detail;
    if (arranged || detail)
        TRY(ios_include(h, "panes/ContentPane.swift"));
    if (arranged || route_bar)
        TRY(ios_include(h, "panes/ArrangementBar.swift"));
    if (h->window_host && (h->owner.chain || h->owner.reloadable))
        put_text(b, "// UIKit can change the stack's own safe area without moving the visible page.\n"
                    "class RouteStack: UINavigationController {\n"
                    "  override func viewSafeAreaInsetsDidChange() {\n"
                    "    super.viewSafeAreaInsetsDidChange()\n"
                    "    guard let content = topViewController?.viewIfLoaded as? SceneContent,\n"
                    "      content.window != nil, let host = content.host, readsNativeHierarchy(host)\n"
                    "    else { return }\n"
                    "    host.scheduleOwnerReport(content)\n"
                    "  }\n"
                    "}\n");
    else
        put_text(b, "typealias RouteStack = UINavigationController\n");
    if (h->route_zoom)
        TRY(ios_include(h, "swift/RouteZoom.swift"));
    if (h->shared_elements)
        TRY(ios_include(h, "motion/SharedElements.swift"));
    if (h->shared_elements && h->images)
        put_text(b, "\n"
                    "/// Until it has its own pixels, an image shows those of the one that it shares a name with.\n"
                    "func lendPixels(_ view: UIView, from source: UIView) {\n"
                    "  guard let view = view as? SceneImageView, view.displayedImage == nil else { return }\n"
                    "  view.displayedImage = (source as? SceneImageView)?.displayedImage\n"
                    "}\n");
    if (route_bar)
        TRY(ios_include(h, "panes/RouteBar.swift"));
    else
        put_text(b, "typealias WindowScreen = ClockScreen\n");
    if (h->page_grounds && h->appearance)
        TRY(ios_include(h, "swift/ClockScreen.swift"));
    else
        put_text(b, "typealias ClockScreen = LaunchScreen\n");
    if (h->owner.edge_bar && h->window_host && h->scroll)
        TRY(ios_include(h, "swift/ScrollEdgeBar.swift"));
    if (arranged)
        TRY(ios_include(h, "panes/ArrangementHost.swift"));
    if (!detail)
        put_text(b, "@MainActor @inline(__always) func bindSearchPanes(_ host: SessionView, _ scene: Snapshot, _ geometry: inout [UInt32]) {}\n"
                    "@MainActor @inline(__always) func resultParent(_ host: SessionView, _ id: UInt32) -> UIView? { nil }\n"
                    "@MainActor @inline(__always) func replacedSearchRoot(_ host: SessionView, _ scene: Snapshot) -> Bool { false }\n"
                    "@MainActor @inline(__always) func layoutSearchPanes(_ host: SessionView) {}\n"
                    "@MainActor @inline(__always) func reportSearchOwners(_ host: SessionView) {}\n"
                    "@MainActor @inline(__always) func revealSearchResults(_ host: SessionView, _ bar: UISearchBar) {}\n"
                    "@MainActor @inline(__always) func searchSidebar(_ host: SessionView, _ outlet: UInt32, _ frame: CGRect) -> CGRect { frame }\n");
    return true;
}

static bool scroll_hooks(struct ios_links *h, bool universal, bool live, bool owner, bool live_only) {
    struct builder *b = &h->out;
    struct ios_owner p = h->owner;
    struct ios_insets i = p.insets;
    bool viewport = h->scroll && h->viewport;
    bool credit = viewport && (live || (h->gestures && p.reorder_credit)
        || ((h->snap || h->field) && i.scroll_credit) || (p.element_scroll && (i.padding || i.scroll_credit)));
    if (credit)
        put_text(b, "struct ReorderClearance: Equatable { let edges: UIEdgeInsets }\n"
                    "@MainActor func reorderCredit(_ view: SessionView, _ id: UInt32) -> UIEdgeInsets {\n"
                    "  view.scrollInsets.applied[id]?.reorder.edges ?? .zero\n"
                    "}\n");
    else {
        if (viewport)
            put_text(b, "struct ReorderClearance: Equatable { @inline(__always) init(edges: UIEdgeInsets) {} }\n");
        if (h->gestures || p.element_scroll || h->snap || (h->field && h->scroll))
            put_text(b, "@inline(__always) func reorderCredit(_ view: SessionView, _ id: UInt32) -> UIEdgeInsets { .zero }\n");
    }
    bool padding = i.padding || live;
    if (padding && viewport) {
        const char *apply = "(_ view: SessionView) {\n  view.applyScrollInsets(cover: view.viewportCover, barChanges: [])\n}\n";
        if (!owner)
            put_format(b, "@MainActor func refreshScrollTerms{}", apply);
        if (i.dynamic_padding && !live)
            put_format(b, "@MainActor func refreshUnpublishedPadding{}", apply);
        if (live)
            put_text(b, "@MainActor func refreshUnpublishedPadding(_ view: SessionView) {\n"
                        "  guard loadedRoutes(view)?.insets.dynamic_padding == true else { return }\n"
                        "  view.applyScrollInsets(cover: view.viewportCover, barChanges: [])\n"
                        "}\n");
        inset(h, "usesScrollPadding", "padding", true);
    }
    bool editor = h->textarea && !h->worker_engine && h->native_hints;
    if (padding && viewport)
        put_text(b, "@MainActor func stripBacking(_ view: UIView, _ frame: CGRect) -> CGRect {\n"
                    "  (view as? ViewportScroll)?.stripFrame(frame) ?? frame\n"
                    "}\n"
                    "@MainActor func stripClipWidth(_ view: UIView, _ width: CGFloat) -> CGFloat {\n"
                    "  guard let strip = view as? ViewportScroll else { return width }\n"
                    "  return width - strip.stripInsets.left - strip.stripInsets.right\n"
                    "}\n");
    if (padding && (viewport || editor))
        put_text(b, "@MainActor func scrollPaddingHook(_ view: SessionView, _ revision: UInt64, _ node: UInt32) -> ExactScrollClearance? {\n"
                    "  guard let session = view.session else { return nil }\n"
                    "  var insets = ExactScrollClearance()\n"
                    "  return exact_session_scroll_clearance(session, revision, node, &insets) ? insets : nil\n"
                    "}\n");
    if (padding && editor)
        put_text(b, "@MainActor func creditTextPadding(_ view: SessionView, _ field: UITextView, _ edges: inout UIEdgeInsets) {\n"
                    "  guard let revision = view.snapshot?.header.revision,\n"
                    "    let paid = scrollPaddingHook(view, revision, UInt32(clamping: field.tag))?.credit else { return }\n"
                    "  // Automatic adjustment can switch off when deducting the band makes the text fit.\n"
                    "  let covered = max(paid.top, paid.left, paid.bottom, paid.right) > 0\n"
                    "  let policy: UIScrollView.ContentInsetAdjustmentBehavior = covered ? .always : .automatic\n"
                    "  if field.contentInsetAdjustmentBehavior != policy { field.contentInsetAdjustmentBehavior = policy }\n"
                    "  let adjusted = field.adjustedContentInset\n"
                    "  let own = field.contentInset\n"
                    "  edges.top -= min(CGFloat(paid.top), max(0, adjusted.top - own.top))\n"
                    "  edges.left -= min(CGFloat(paid.left), max(0, adjusted.left - own.left))\n"
                    "  edges.bottom -= min(CGFloat(paid.bottom), max(0, adjusted.bottom - own.bottom))\n"
                    "  edges.right -= min(CGFloat(paid.right), max(0, adjusted.right - own.right))\n"
                    "}\n");
    if (viewport && !h->canvas && (p.scroll_policy || universal)) {
        TRY(ios_include(h, "swift/ScrollPolicy.swift"));
        if (p.scroll_content_inset || universal)
            put_text(b, "@MainActor func appliedScrollMarginWidth(_ view: SessionView, _ id: UInt32) -> CGFloat {\n"
                        "  guard let margin = view.scrollInsets.applied[id]?.policy?.content else { return 0 }\n"
                        "  return margin.left + margin.right\n"
                        "}\n");
    }
    if (owner && h->scroll) {
        reader(b, "usesScrollTerms", !live_only ? "true" : live ? "usesLoadedOwners(view)" : "readsNativeHierarchy(view)");
        put_text(b, "@MainActor func refreshScrollTerms(_ view: SessionView, within owner: UIView? = nil) {\n"
                    "  if usesScrollTerms(view) {\n"
                    "    view.applyReportedInsets(within: owner)\n"
                    "  } else if owner == nil && usesScrollPadding(view) {\n"
                    "    view.applyScrollInsets(cover: view.viewportCover, barChanges: [])\n"
                    "  }\n"
                    "}\n"
                    "@MainActor func scrollTermsHook(_ view: SessionView, _ revision: UInt64, _ node: UInt32) -> ExactScrollTerms? {\n"
                    "  guard usesScrollTerms(view), let session = view.session else { return nil }\n"
                    "  var terms = ExactScrollTerms()\n"
                    "  return exact_session_scroll_terms(session, revision, node, &terms) ? terms : nil\n"
                    "}\n");
    }
    return true;
}

bool ios_owner_hooks(struct ios_links *h) {
    struct builder *b = &h->out;
    struct ios_owner p = h->owner;
    bool universal = h->resident || h->development || p.reloadable;
    bool live = h->window_host && p.reloadable;
    bool arranged = p.arrangement && h->window_host && h->scroll;
    bool owner = p.enabled || p.reloadable;
    bool live_only = p.reloadable && !p.enabled;
    bool mounted = h->window_host || h->alerts;
    TRY(margin_hooks(h, universal));
    TRY(link_hooks(h));
    TRY(panes(h, arranged));
    if (live)
        put_text(b, "@MainActor func usesLoadedOwners(_ view: SessionView, routed: Bool = false) -> Bool {\n"
                    "  if readsNativeHierarchy(view, routed: routed) { return true }\n"
                    "  guard let routes = loadedRoutes(view) else { return false }\n"
                    "  return !routes.fitted.isEmpty || (routes.insets.controller && (!routed || routes.insets.routed))\n"
                    "}\n");
    if (live || (owner && h->window_host && p.insets.routed))
        reader(b, "usesOwnerViewport", live ? "usesLoadedOwners(view, routed: true)" : "true");
    if (h->fold_env && p.document_regions)
        reader(b, "usesDocumentRegions", "true");
    if (live || (p.insets.regions && mounted))
        inset(h, "usesOwnerRegions", "regions", true);
    if (owner && h->window_host) {
        put_text(b, "@MainActor func refreshMountedOwners(_ view: SessionView) {\n");
        if (live_only)
            put_text(b, "  guard usesLoadedOwners(view) else { return }\n");
        if (arranged)
            put_text(b, "  reportArrangedOwners(view)\n");
        put_text(b, "  reportSearchOwners(view)\n"
                    "  for controller in view.controllers.values {\n"
                    "    if let content = controller.viewIfLoaded as? SceneContent, content.window != nil {\n"
                    "      view.scheduleOwnerReport(content)\n"
                    "    }\n"
                    "  }\n"
                    "}\n");
    }
    if (p.owner_keyboard && mounted)
        reader(b, "usesOwnerKeyboard", "true");
    if (p.owner_keyboard && h->window_host)
        put_text(b, "@MainActor func refreshOwnerKeyboards(_ view: SessionView) {\n"
                    "  refreshMountedOwners(view)\n"
                    "}\n");
    if (p.keep_height)
        reader(b, "keepsViewportHeight", "true");
    if (live || p.insets.keyboard)
        inset(h, "readsKeyboardHeight", "keyboard", true);
    if (h->snap)
        TRY(ios_include(h, "swift/SnapAreas.swift"));
    TRY(scroll_hooks(h, universal, live, owner, live_only));
    TRY(ios_sheet_ground(h));
    if (!h->window_host || (!h->modal_sheets && !owner))
        return true;
    put_text(b, "@MainActor func sceneContentDidLayoutHook(_ view: SessionView, _ content: UIView) {\n"
                "  guard let c = content as? SceneContent else { return }\n");
    if (h->modal_sheets)
        put_text(b, "  view.sceneContentDidLayout(c)\n");
    if (owner)
        put_text(b, "  view.scheduleOwnerReport(c, layout: true)\n");
    put_text(b, "}\n");
    if (h->modal_sheets)
        put_text(b, "@MainActor func scheduleModalBoundsSyncHook(_ view: SessionView) { view.scheduleModalBoundsSync() }\n");
    struct slice fitted = ios_fits_route(h, "view");
    if (fitted.length) {
        TRY(ios_include(h, "swift/RouteFit.swift"));
        put_format(b, "@MainActor func refreshFitOwner(_ view: SessionView, _ id: UInt32) {{\n"
                      "  guard let entry = view.entryByNode[id], entry.modal_group != 0,\n"
                      "    {},\n"
                      "    let nav = view.modals.navigation[entry.modal_group], !nav.isBeingDismissed,\n"
                      "    let page = view.controllers[entry.visit], page.navigationController === nav,\n"
                      "    let sheet = nav.sheetPresentationController,\n"
                      "    let fit = objc_getAssociatedObject(sheet, RouteFit.key) as? RouteFit,\n"
                      "    fit.visit == entry.visit, fit.measure(view, page)\n"
                      "  else {{ return }}\n"
                      "  sheet.invalidateDetents()\n"
                      "}}\n"
                      "@MainActor func refreshFitDetents(_ view: SessionView, _ frames: Set<UInt32>, _ touched: Set<UInt32>) {{\n"
                      "  for nav in view.modals.navigation.values {{\n"
                      "    guard let tag = nav.viewControllers.first?.viewIfLoaded?.tag, let id = UInt32(exactly: tag),\n"
                      "      frames.contains(id) || touched.contains(id) else {{ continue }}\n"
                      "    refreshFitOwner(view, id)\n"
                      "  }}\n"
                      "}}\n", fitted);
    }
    if (owner)
        put_format(b, "@MainActor func acceptsOwner(_ view: SessionView, _ route: UInt32) -> Bool {{ route != 0{} }}\n",
                   live_only ? " && usesLoadedOwners(view)" : "");
    return true;
}
