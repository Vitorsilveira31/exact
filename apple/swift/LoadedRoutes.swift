// Build the route table once from the loaded plan. A fitted height, unlike its
// declaration, belongs to one presentation and must follow that visit.
private final class LoadedRoutes {
  typealias Detent = UISheetPresentationController.Detent

  struct Stop {
    let declared: Int
    let unit: String
    let value: Double
    let id: Detent.Identifier
  }

  struct Preferences {
    let edgeAttached: Bool
    let scrollExpands: Bool?
    let widthFollows: Bool?
    let undimmed: Int
  }

  let insets: ExactInsetReaders
  var sizes: [UInt32: (style: UIModalPresentationStyle, width: CGFloat)] = [:]
  var placements: [UInt32: Int] = [:]
  var preferences: [UInt32: Preferences] = [:]
  var routes: [UInt32: [Stop]] = [:]
  var hasFit = false
  var pages: [UInt32: [Stop]] = [:]

  init(_ session: UnsafeMutableRawPointer) {
    insets = exact_session_inset_readers(session)
    let context = Unmanaged.passUnretained(self).toOpaque()
    exact_session_sheet_preferences(
      session, context,
      { raw, route, form, width in
        guard let raw else { return }
        let table = Unmanaged<LoadedRoutes>.fromOpaque(raw).takeUnretainedValue()
        table.sizes[route] = (form ? .formSheet : .pageSheet, CGFloat(width))
      },
      { raw, route, edge, expands, follows, limit in
        guard let raw else { return }
        let table = Unmanaged<LoadedRoutes>.fromOpaque(raw).takeUnretainedValue()
        table.preferences[route] = Preferences(
          edgeAttached: edge, scrollExpands: expands?.pointee,
          widthFollows: follows?.pointee, undimmed: limit)
      },
      { raw, route, placement in
        guard let raw else { return }
        let table = Unmanaged<LoadedRoutes>.fromOpaque(raw).takeUnretainedValue()
        table.placements[route] = Int(placement)
      })
    exact_session_route_stops(session, context) { raw, route, index, unit, value in
      guard let raw, let unit else { return }
      let table = Unmanaged<LoadedRoutes>.fromOpaque(raw).takeUnretainedValue()
      table.routes[route, default: []].append(
        table.stop("route", route, index, String(cString: unit), value))
    }
    exact_session_page_stops(session, context) { raw, page, index, unit, value in
      guard let raw, let unit else { return }
      let table = Unmanaged<LoadedRoutes>.fromOpaque(raw).takeUnretainedValue()
      table.pages[page, default: []].append(
        table.stop("page", page, index, String(cString: unit), value))
    }
  }

  private func stop(_ scope: String, _ key: UInt32, _ index: Int, _ name: String, _ value: Double)
    -> Stop
  {
    if name == "fit" { hasFit = true }
    let id: Detent.Identifier
    switch name {
    case "medium": id = .medium
    case "large": id = .large
    default: id = .init("exact.\(scope).\(key).\(name).\(index)")
    }
    return Stop(declared: index, unit: name, value: value, id: id)
  }

  @MainActor func stops(_ host: SessionView, _ route: UInt32, _ visit: UInt64) -> [Stop]? {
    if let declared = routes[route] { return declared }
    guard !pages.isEmpty, let tag = host.controllers[visit]?.viewIfLoaded?.tag,
      let node = UInt32(exactly: tag), let page: ExactSceneSite = host.snapshot?.row(node, .site)
    else { return nil }
    return pages[page.site]
  }

  @MainActor func fits(_ host: SessionView, _ entry: ExactSceneEntry) -> Bool {
    stops(host, entry.route, entry.visit)?.contains { $0.unit == "fit" } == true
  }

  @MainActor
  func apply(_ route: UInt32, to sheet: UISheetPresentationController) {
    if #available(iOS 27.0, *), let placement = placements[route] {
      switch placement {
      case 1: sheet.preferredPlacement = .leading
      case 2: sheet.preferredPlacement = .center
      case 3: sheet.preferredPlacement = .trailing
      default: sheet.preferredPlacement = .automatic
      }
    }
    guard let options = preferences[route] else { return }
    if options.edgeAttached { sheet.prefersEdgeAttachedInCompactHeight = true }
    if let expands = options.scrollExpands {
      sheet.prefersScrollingExpandsWhenScrolledToEdge = expands
    }
    if let follows = options.widthFollows {
      sheet.widthFollowsPreferredContentSizeWhenEdgeAttached = follows
    }
    if let limit = routes[route]?.first(where: { $0.declared == options.undimmed - 1 })?.id {
      sheet.largestUndimmedDetentIdentifier = limit
    }
  }

  @MainActor
  func detents(_ host: SessionView, _ route: UInt32, _ visit: UInt64) -> [Detent]? {
    stops(host, route, visit)?.map { stop in
      switch stop.unit {
      case "medium": return .medium()
      case "large": return .large()
      case "fit": return fittedRouteDetent(host, visit, stop.id)
      case "pct":
        return .custom(identifier: stop.id) { max(1, $0.maximumDetentValue * CGFloat(stop.value)) }
      default:
        return .custom(identifier: stop.id) {
          min(max(1, CGFloat(stop.value)), $0.maximumDetentValue)
        }
      }
    }
  }
}

@MainActor private func loadedRoutes(_ view: SessionView) -> LoadedRoutes? {
  guard let session = view.session else { return nil }
  let key = unsafeBitCast(LoadedRoutes.self, to: UnsafeRawPointer.self)
  if let stops = objc_getAssociatedObject(view, key) as? LoadedRoutes { return stops }
  let stops = LoadedRoutes(session)
  objc_setAssociatedObject(view, key, stops, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  return stops
}

@MainActor func configureRouteSheet(
  _ view: SessionView, _ route: UInt32, _ nav: UINavigationController
) {
  let size = loadedRoutes(view)?.sizes[route]
  nav.modalPresentationStyle = size?.style ?? .automatic
  if let width = size?.width, width > 0 {
    // UIKit caps a form's detents at the preferred height, even when it is zero.
    nav.preferredContentSize = CGSize(width: width, height: view.bounds.height)
  }
}

@MainActor func routeInitialDetent(_ view: SessionView, _ route: UInt32)
  -> UISheetPresentationController.Detent.Identifier?
{
  guard let stops = loadedRoutes(view)?.routes[route], stops.first?.declared != 0 else {
    return nil
  }
  return stops.first { $0.declared == 0 }?.id
}

@MainActor func requestedSheetStop(_ view: SessionView, _ root: ExactSceneEntry)
  -> UISheetPresentationController.Detent.Identifier?
{
  guard let row: ExactSceneChrome = view.snapshot?.row(root.node, .chrome),
    row.selected_detent > 0,
    row.sheet_stops == 0 || row.sheet_stops & (1 << (row.selected_detent - 1)) != 0
  else { return nil }
  return loadedRoutes(view)?.stops(view, root.route, root.visit)?.first {
    $0.declared == Int(row.selected_detent) - 1
  }?.id
}

/// The stops of the route in declaration order.
@MainActor private func sheetStopIds(_ view: SessionView, _ root: ExactSceneEntry)
  -> [UISheetPresentationController.Detent.Identifier]?
{
  loadedRoutes(view)?.routes[root.route]?.sorted { $0.declared < $1.declared }.map(\.id)
}
