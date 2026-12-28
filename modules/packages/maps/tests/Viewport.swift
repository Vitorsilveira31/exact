import ExactAppModules
import MapKit

import enum ExactModules.ModuleCallError

private final class PlacesServer: URLProtocol, @unchecked Sendable {
  static let started = DispatchSemaphore(value: 0)
  static let stopped = DispatchSemaphore(value: 0)

  override class func canInit(with request: URLRequest) -> Bool {
    request.url?.host == "places.test"
  }
  override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }
  override func startLoading() {
    let url = request.url!
    if url.path == "/pending" {
      Self.started.signal()
      return
    }
    let folder = Bundle.main.resourceURL!.appendingPathComponent("assets")
    let data = try? Data(contentsOf: folder.appendingPathComponent(url.lastPathComponent))
    let response = HTTPURLResponse(
      url: url, statusCode: data == nil ? 503 : 200, httpVersion: nil, headerFields: nil)!
    client!.urlProtocol(self, didReceive: response, cacheStoragePolicy: .notAllowed)
    // A valid body must still be refused on a server error.
    client!.urlProtocol(
      self, didLoad: data ?? Data(#"{"type":"FeatureCollection","features":[]}"#.utf8))
    client!.urlProtocolDidFinishLoading(self)
  }
  override func stopLoading() {
    if request.url?.path == "/pending" { Self.stopped.signal() }
  }
}

/// One pin and one picture at the same place, moved apart and ranked.
@MainActor private func pictures(
  _ map: MapInstance, _ camera: MKMapView, _ center: MapCenter, _ zoom: Double,
  _ wait: @MainActor (UInt, () -> Bool) -> Void
) throws {
  let double = "@2x.png"
  let folder = Bundle.main.resourceURL!.appendingPathComponent("assets")
  try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
  for name in ["shop\(double)", "shop-on\(double)", "trial.png"] {
    let bitmap = NSBitmapImageRep(
      bitmapDataPlanes: nil, pixelsWide: 80, pixelsHigh: 120, bitsPerSample: 8, samplesPerPixel: 4,
      hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    try bitmap.representation(using: .png, properties: [:])!
      .write(to: folder.appendingPathComponent(name))
  }
  func place(_ markers: MapMarker..., mapType: MapType? = nil) throws {
    try map.update(
      .init(
        center: center, zoom: zoom, cameraPaddingBottom: nil, mapType: mapType, polylines: nil,
        polygons: nil, markers: markers, points: nil))
  }
  func shop(_ image: String, _ x: Double? = nil, _ priority: Double? = nil) -> MapMarker {
    MapMarker(
      id: "shop", coordinate: center, label: "Shop", title: "Shop, open", image: image,
      anchor: .bottom, offsetX: x, collisionPriority: priority)
  }
  func pin() -> MKAnnotation { camera.annotations.first { $0.title == "Shop" }! }
  func view() -> MKAnnotationView? { camera.view(for: pin()) }
  let price = MapMarker(id: "flat", coordinate: center, label: "$249")

  try place(shop("assets/shop\(double)"), mapType: .satellite)
  wait(#line) { view() != nil }
  let (first, shown) = (pin(), view()!)
  let point = camera.convert(first.coordinate, toPointTo: camera)
  let frame = shown.convert(shown.bounds, to: camera)
  precondition(frame.size == CGSize(width: 40, height: 60))
  precondition(abs(frame.midX - point.x) < 1 && abs(frame.maxY - point.y) < 1, "\(frame) \(point)")
  precondition(shown.accessibilityLabel() == "Shop, open")
  precondition(camera.preferredConfiguration is MKImageryMapConfiguration)

  let image = shown.image
  try place(shop("assets/shop-on\(double)", 100), price)
  precondition(pin() === first && view() === shown && shown.image !== image)
  precondition(abs(shown.convert(shown.bounds, to: camera).midX - point.x - 100) < 1)
  precondition(camera.preferredConfiguration is MKStandardMapConfiguration)

  try place(shop("assets/none.png"), price)
  precondition(view() === shown && camera.annotations.count == 2)

  // The price has no priority and stays. The shop returns as soon as it has room.
  try place(shop("assets/shop\(double)", 0, 1), price)
  wait(#line) { view()?.isHidden == true }
  try place(shop("assets/shop\(double)", 100, 1), price)
  wait(#line) { view()?.isHidden == false }
  try place(shop("assets/shop\(double)", 0), price)
  wait(#line) { camera.annotations.allSatisfy { camera.view(for: $0)?.isHidden == false } }

  // The session hands every prop over as text.
  try map.setProps([
    "center": "{\"latitude\":\(center.latitude),\"longitude\":\(center.longitude)}",
    "zoom": "\(zoom)", "mapType": "hybrid",
  ])
  precondition(camera.preferredConfiguration is MKHybridMapConfiguration)
}

@main struct Viewport {
  @MainActor static func main() throws {
    NSApplication.shared.finishLaunching()
    let world = MKMapRect.world
    let width = world.size.width
    func visible(
      _ rect: MKMapRect, _ size: CGSize = CGSize(width: 512, height: 256),
      latitude: Double = 0, longitude: Double = 0
    ) -> MapRegion? {
      MapRegion.visible(
        center: CLLocationCoordinate2D(latitude: latitude, longitude: longitude),
        rect: rect, size: size)
    }

    let full = visible(world)!
    precondition(full.bounds.west == -180 && full.bounds.east == 180 && full.zoom == 0)
    let phone = visible(world, CGSize(width: 390, height: 320))!
    var events: [String] = []
    var regions = [MapRegion]()
    let map = MapInstance(
      events: ExactNativeEvents(
        emit: { _, text in
          events.append(text)
          guard text.contains("onregionchange") else { return }
          struct Event: Decodable { let args: [MapRegion] }
          regions += try! JSONDecoder().decode(Event.self, from: Data(text.utf8)).args
        }, onIntrinsicSize: { _ in }))
    let outside = MapCenter(latitude: 91, longitude: 20)
    let badPin = MapMarker(id: "flat", coordinate: outside, label: "$249")
    let initial: Void? = try? map.update(
      .init(
        center: phone.center, zoom: 4, cameraPaddingBottom: nil, mapType: nil, polylines: nil,
        polygons: nil,
        markers: [badPin], points: nil))
    precondition(initial == nil && events.isEmpty)
    try map.update(
      .init(
        center: phone.center, zoom: phone.zoom, cameraPaddingBottom: nil, mapType: nil,
        polylines: nil,
        polygons: nil, markers: nil, points: nil))
    precondition(phone.zoom == 0 && phone.bounds == full.bounds)
    let close = visible(MKMapRect(x: 0, y: 0, width: 1, height: 1))!
    precondition(close.zoom == 22)
    for zoom in [-1.0, 23.0] {
      try map.update(
        .init(
          center: phone.center, zoom: zoom, cameraPaddingBottom: nil, mapType: nil, polylines: nil,
          polygons: nil,
          markers: nil, points: nil))
    }

    // Two moves in a row: the app's answer to the first arrives after the second.
    map.view.frame = CGRect(x: 0, y: 0, width: 320, height: 300)
    let window = NSWindow(
      contentRect: map.view.frame, styleMask: [.titled], backing: .buffered, defer: false)
    window.contentView = map.view
    map.view.layoutSubtreeIfNeeded()
    let camera = map.view.subviews.compactMap { $0 as? MKMapView }.first!
    func move(_ longitude: Double) -> MapRegion {
      let point = MKMapPoint(CLLocationCoordinate2D(latitude: 10, longitude: longitude))
      let side = width / 16
      camera.setVisibleMapRect(
        MKMapRect(x: point.x - side / 2, y: point.y - side / 2, width: side, height: side),
        animated: false)
      return MapRegion.visible(
        center: camera.centerCoordinate, rect: camera.visibleMapRect, size: camera.bounds.size)!
    }
    let first = move(20)
    let second = move(40)
    func request(_ center: MapCenter, _ zoom: Double) throws {
      try map.update(
        .init(
          center: center, zoom: zoom, cameraPaddingBottom: nil, mapType: nil, polylines: nil,
          polygons: nil,
          markers: nil, points: nil))
    }
    try request(first.center, first.zoom)
    precondition(camera.centerCoordinate.longitude == second.center.longitude)
    try request(second.center, second.zoom)
    precondition(camera.centerCoordinate.longitude == second.center.longitude)

    let center = MapCenter(latitude: 10, longitude: 60)
    try request(center, second.zoom)
    precondition(abs(camera.centerCoordinate.longitude - 60) < 0.001)

    // A store card can open after a pan, before the app echoes the new camera.
    let anchorRegion = move(65)
    let anchor = camera.centerCoordinate
    let scale = camera.visibleMapRect.size.width / camera.bounds.width
    func check(_ inset: CGFloat) {
      map.view.layoutSubtreeIfNeeded()
      precondition(camera.frame == map.view.bounds)
      let frame = camera.safeAreaRect
      let displayed = MapRegion.visible(
        center: camera.centerCoordinate, rect: camera.visibleMapRect, size: frame.size)
      precondition(regions.last == displayed)
      precondition(camera.safeAreaInsets.bottom == inset)
      let point = camera.convert(anchor, toPointTo: camera)
      precondition(abs(point.x - frame.midX) < 0.1 && abs(point.y - frame.midY) < 0.1)
      precondition(abs(camera.visibleMapRect.size.width / scale - frame.width) < 0.1)
      precondition(abs(camera.visibleMapRect.size.height / scale - frame.height) < 0.1)
    }
    let props = ["center": #"{"latitude":10,"longitude":60}"#, "zoom": String(second.zoom)]
    func pad(_ value: String) throws {
      var padded = props
      padded["cameraPaddingBottom"] = value
      try map.setProps(padded)
    }
    let before = regions.count
    try pad("88")
    check(88)
    try pad("88")
    precondition(regions.count == before + 1)
    do {
      try pad("-1")
      preconditionFailure("Negative padding was accepted")
    } catch ModuleCallError.invalidArgument(field: "cameraPaddingBottom", detail: _) {
      // The provider rejects the edit before the mount handles the failure.
      check(88)
    }
    map.view.additionalSafeAreaInsets = NSEdgeInsets(top: 19, left: 44, bottom: 34, right: 20)
    check(122)
    precondition(camera.safeAreaRect.width == 256 && camera.safeAreaRect.minY == 19)
    map.view.frame.size.height = 360
    check(122)
    try map.setProps(props)
    check(34)
    map.view.additionalSafeAreaInsets = NSEdgeInsets()
    check(0)
    precondition(abs(camera.centerCoordinate.longitude - anchorRegion.center.longitude) < 0.001)

    func setBottomInset(_ inset: CGFloat) {
      map.view.additionalSafeAreaInsets.bottom = inset
      map.view.layoutSubtreeIfNeeded()
    }
    // While the safe area covers the map, an echo can bring new padding
    // without replacing the move waiting for the next visible layout.
    let echo = regions.last!
    setBottomInset(map.view.bounds.height)
    try map.update(
      .init(
        center: MapCenter(latitude: 10, longitude: 75), zoom: 12,
        cameraPaddingBottom: nil, mapType: nil, polylines: nil, polygons: nil, markers: nil,
        points: nil))
    try map.update(
      .init(
        center: echo.center, zoom: echo.zoom, cameraPaddingBottom: 88, mapType: nil, polylines: nil,
        polygons: nil, markers: nil, points: nil))
    setBottomInset(0)
    precondition(abs(camera.centerCoordinate.longitude - 75) < 0.001)
    precondition(abs(regions.last!.zoom - 12) < 0.001 && camera.safeAreaInsets.bottom == 88)

    // A camera-only update back to the displayed region cancels a queued move.
    let current = regions.last!
    setBottomInset(map.view.bounds.height)
    let moveEast = MapInstance.Props(
      center: MapCenter(latitude: 10, longitude: 90), zoom: 13, cameraPaddingBottom: 88,
      mapType: nil,
      polylines: nil, polygons: nil, markers: nil, points: nil)
    try map.update(moveEast)
    try map.update(
      .init(
        center: current.center, zoom: current.zoom, cameraPaddingBottom: 88, mapType: nil,
        polylines: nil,
        polygons: nil, markers: nil, points: nil))
    setBottomInset(0)
    precondition(abs(camera.centerCoordinate.longitude - 75) < 0.001)
    precondition(abs(regions.last!.zoom - 12) < 0.001)

    // Insets can exceed the view's height while its container collapses.
    setBottomInset(map.view.bounds.height + 10)
    try map.update(moveEast)
    precondition(abs(camera.centerCoordinate.longitude - 75) < 0.001)
    setBottomInset(0)
    precondition(abs(camera.centerCoordinate.longitude - 90) < 0.001)
    precondition(abs(regions.last!.zoom - 13) < 0.001)

    window.makeKeyAndOrderFront(nil)
    window.becomeKey()
    defer { window.orderOut(nil) }
    map.view.layoutSubtreeIfNeeded()
    // Return immediately to the exact camera MapKit reported for the first request.
    try request(center, second.zoom)
    let home = MapRegion.visible(
      center: camera.centerCoordinate, rect: camera.visibleMapRect, size: camera.bounds.size)!
    try request(home.center, home.zoom)
    try request(MapCenter(latitude: 10, longitude: 80), home.zoom)
    precondition(abs(camera.centerCoordinate.longitude - 80) < 0.001)
    try request(home.center, home.zoom)
    precondition(abs(camera.centerCoordinate.longitude - 60) < 0.001, "Return to home was lost")

    let east = MapCenter(latitude: 10, longitude: 61)
    let north = MapCenter(latitude: 11, longitude: 60)
    let area = MapPolygon(
      id: "area", coordinates: [center, east, north], color: "#164985",
      width: 2, fillColor: "#64b5f680", zIndex: 0)
    let pin = MapMarker(id: "flat", coordinate: center, label: "$249")
    func edit(_ points: [MapCenter], z: Double) throws {
      let line = MapPolyline(
        id: "metro", coordinates: points, color: "#d42e12", width: 6, zIndex: z)
      try map.update(
        .init(
          center: center, zoom: second.zoom, cameraPaddingBottom: nil, mapType: nil,
          polylines: points.isEmpty ? [] : [line],
          polygons: [area], markers: [pin], points: nil))
    }
    func wait(_ line: UInt = #line, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() && Date() < deadline {
        if let event = NSApp.nextEvent(
          matching: .any, until: Date().addingTimeInterval(0.05), inMode: .default, dequeue: true)
        {
          NSApp.sendEvent(event)
        }
      }
      precondition(ready(), line: line)
    }
    try edit([center, east], z: 1)
    let polygon = camera.overlays[0]
    let line = camera.overlays[1]
    let price = camera.annotations.first { $0.title == "$249" }!
    wait { camera.view(for: price)?.isHidden == false && camera.renderer(for: line) != nil }
    let badge = camera.view(for: price)!
    precondition((camera.renderer(for: line) as? MKPolylineRenderer)?.lineWidth == 6)
    precondition((camera.renderer(for: polygon) as? MKPolygonRenderer)?.fillColor != nil)
    let renderer = camera.renderer(for: line)!
    try edit([center, east], z: -1)
    precondition(camera.overlays[0] === line && camera.overlays[1] === polygon)
    wait { camera.renderer(for: line) === renderer }
    let panned = move(61)
    let count = events.count
    try map.update(
      .init(
        center: outside, zoom: 0, cameraPaddingBottom: nil, mapType: nil, polylines: nil,
        polygons: nil,
        markers: nil, points: nil))
    precondition(events.count == count + 1 && events.last!.contains("unavailable"))
    precondition(
      camera.centerCoordinate.longitude == panned.center.longitude && camera.overlays[0] === line)

    try edit([center, north, east], z: -1)
    precondition(
      camera.overlays[1] === polygon && (camera.overlays[0] as? MKPolyline)?.pointCount == 3)
    try edit([center, center], z: 1)
    precondition(events.last!.contains("unavailable") && camera.overlays[1] === polygon)
    try edit([], z: 1)
    precondition(camera.overlays.count == 1 && camera.overlays[0] === polygon)
    precondition(camera.centerCoordinate.longitude == panned.center.longitude)
    precondition(camera.view(for: price) === badge)
    try edit([center, east], z: 1)
    precondition(camera.view(for: price) === badge && !badge.bounds.isEmpty)
    func press(_ badge: MKAnnotationView, line: UInt = #line) {
      let point = camera.convert(badge.annotation!.coordinate, toPointTo: nil)
      func badgeCenter() -> CGPoint {
        badge.convert(NSPoint(x: badge.bounds.midX, y: badge.bounds.midY), to: nil)
      }
      // MapKit can finish drawing the marker before it accepts clicks at the new position.
      wait(line) {
        window.displayIfNeeded()
        CATransaction.flush()
        guard abs(badgeCenter().x - point.x) < 1,
          map.view.hitTest(badgeCenter())?.isDescendant(of: badge) == true,
          let layer = badge.layer, let drawn = layer.presentation(),
          let root = camera.layer, let surface = root.presentation()
        else { return false }
        let target = layer.convert(layer.bounds, to: root)
        let frame = drawn.convert(drawn.bounds, to: surface)
        return drawn.opacity > 0 && abs(frame.midX - target.midX) < 1
          && abs(frame.midY - target.midY) < 1
      }
      for type in [NSEvent.EventType.leftMouseDown, .leftMouseUp] {
        let click = NSEvent.mouseEvent(
          with: type, location: badgeCenter(), modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime,
          windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: 1,
          pressure: type == .leftMouseDown ? 1 : 0)!
        NSApp.postEvent(click, atStart: false)
      }
    }
    press(badge)
    wait { events.contains { $0.contains("markerpress") && $0.contains("flat") } }

    try pictures(map, camera, center, second.zoom, wait)

    let tests = URL(fileURLWithPath: CommandLine.arguments[1])
    struct Example: Decodable {
      let text: String
      let ids: [String]?
      let says: String?
    }
    let cases = try Data(contentsOf: tests.appendingPathComponent("points.json"))
    for example in try JSONDecoder().decode([Example].self, from: cases) {
      do {
        let ids = try Place.read(Data(example.text.utf8)).map(\.id)
        precondition(ids == example.ids)
      } catch {
        precondition(error.localizedDescription.contains(example.says!))
      }
    }
    let file = try Data(contentsOf: tests.appendingPathComponent("places/assets/places.geojson"))
    try file.write(to: Bundle.main.resourceURL!.appendingPathComponent("assets/places.geojson"))
    let places = try Place.read(file)
    func groups(_ cluster: Bool, _ property: String? = nil, _ values: Set<String> = []) -> [Int] {
      Group.visible(
        places, rect: .world, scale: 128, cluster: cluster, property: property, values: values
      ).map(\.count).sorted()
    }
    precondition(groups(true) == [1, 1, 2])
    precondition(groups(false) == [1, 1, 1, 1])
    precondition(groups(true, "kind", ["cafe"]) == [1, 1])
    precondition(groups(true, "kind").isEmpty)

    let folder = Bundle.main.resourceURL!.appendingPathComponent("assets")
    let image = folder.appendingPathComponent("trial.png")
    let marker = MapMarker(
      id: "trial", coordinate: center, label: "Trial", image: "assets/trial.png")
    func trial(_ points: [MapPoints]) throws {
      try map.update(
        .init(
          center: center, zoom: 5, cameraPaddingBottom: nil, mapType: .satellite,
          polylines: nil, polygons: nil, markers: [marker], points: points))
    }
    let beforeTrial = events.count
    try trial([MapPoints(src: "assets/trial.json", color: "invalid")])
    precondition(events.count == beforeTrial + 1 && events.last!.contains("unavailable"))
    try Data().write(to: image)
    try trial([])
    precondition(events.count == beforeTrial + 2 && events.last!.contains("unavailable"))
    precondition(camera.preferredConfiguration is MKHybridMapConfiguration)

    let twins = [places[0], Place(id: "twin", x: places[0].x, y: places[0].y, properties: [:])]
    let atLimit = Group.visible(
      twins, rect: .world, scale: 0.125, cluster: true, property: nil, values: [])
    precondition(atLimit.map(\.count) == [2])
    let near = Place(id: "near", x: places[0].x + 1, y: places[0].y, properties: [:])
    let rounded = Group.visible(
      twins + [near], rect: .world, scale: Group.minimumScale.nextUp, cluster: true,
      property: nil, values: [])
    precondition(rounded.map(\.count) == [2, 1])
    for edge in [0.0, width] {
      let across = [2.0, width - 6].map {
        Place(id: String($0), x: $0, y: width / 2, properties: [:])
      }
      let rect = MKMapRect(x: edge - 100, y: 0, width: 200, height: width)
      let joined = Group.visible(
        across, rect: rect, scale: 1, cluster: true, property: nil, values: [])
      precondition(joined.count == 1 && joined[0].count == 2 && joined[0].x == edge - 2)
      let separate = Group.visible(
        across, rect: rect, scale: 1, cluster: false, property: nil, values: [])
      precondition(separate.count == 2)
      for group in joined + separate {
        precondition(CLLocationCoordinate2DIsValid(group.coordinate))
        precondition(abs(group.coordinate.longitude) > 179.99)
      }
    }
    let remote = MKMapRect(x: 1e22, y: 0, width: 1e15, height: width)
    precondition(
      Group.visible(places, rect: remote, scale: 1, cluster: true, property: nil, values: [])
        .isEmpty)

    func show(
      _ filter: MapFilter?, _ src: String = "places.geojson", cluster: Bool = true,
      color: String = "light-dark(#a92d21, #ff9b90)"
    ) throws {
      let source = MapPoints(
        src: src.hasPrefix("https:") ? src : "assets/" + src, cluster: cluster,
        color: color, filter: filter)
      try map.update(
        .init(
          center: MapCenter(latitude: 37.795, longitude: -122.394), zoom: 12,
          cameraPaddingBottom: 88, mapType: nil, polylines: nil, polygons: nil, markers: nil,
          points: [source]))
    }
    func placeView(_ name: String) -> MKAnnotationView? {
      camera.annotations.compactMap { camera.view(for: $0) }.first {
        $0.accessibilityLabel() == name
      }
    }
    window.appearance = NSAppearance(named: .aqua)
    map.view.additionalSafeAreaInsets = NSEdgeInsets(top: 0, left: 44, bottom: 0, right: 20)
    try show(nil)
    wait { placeView("2 places") != nil }
    func red() -> CGFloat {
      let image = placeView("2 places")!.image!
      let pixels = NSBitmapImageRep(data: image.tiffRepresentation!)!
      return pixels.colorAt(x: pixels.pixelsWide / 4, y: pixels.pixelsHigh / 2)!
        .usingColorSpace(.sRGB)!.redComponent
    }
    wait { (0.60...0.75).contains(red()) }
    window.appearance = NSAppearance(named: .darkAqua)
    wait { red() > 0.9 }
    let clusterWidth = camera.visibleMapRect.size.width
    let expected = hypot(places[0].x - places[1].x, places[0].y - places[1].y) / 75
    press(placeView("2 places")!)
    wait {
      camera.visibleMapRect.size.width < clusterWidth / 2 && placeView("ferry") != nil
        && placeView("pier") != nil
    }
    precondition(
      abs(camera.visibleMapRect.size.width / camera.safeAreaRect.width - expected) < 0.001)
    press(placeView("ferry")!)
    wait { events.contains { $0.contains("pointpress") && $0.contains("ferry") } }
    let zoomed = camera.visibleMapRect
    try show(MapFilter(property: "kind", values: ["cafe"]))
    wait { placeView("pier") == nil && placeView("ferry") != nil }
    precondition(MKMapRectEqualToRect(camera.visibleMapRect, zoomed))

    try Data("{}".utf8).write(to: folder.appendingPathComponent("bad.json"))
    let original = (map.view as! MapSurface).files[0]
    try show(MapFilter(property: "other", values: []), "bad.json")
    wait { events.contains { $0.contains("unavailable") && $0.contains("bad.json") } }
    let failed = (map.view as! MapSurface).files[0]
    var settled = false
    Task {
      await failed.draw?.value
      settled = true
    }
    wait { settled }
    precondition(placeView("ferry") != nil && placeView("pier") == nil)
    try show(nil)
    precondition((map.view as! MapSurface).files[0] === original)
    wait { placeView("pier") != nil }
    // The places are 45 points apart in the safe area, but over 50 in the full frame.
    camera.setVisibleMapRect(
      zoomed.insetBy(dx: -zoomed.width / 3, dy: -zoomed.height / 3), animated: false)
    wait { placeView("2 places") != nil }
    camera.setVisibleMapRect(zoomed.offsetBy(dx: 10000, dy: 0), animated: false)
    wait { camera.annotations.isEmpty }
    camera.setVisibleMapRect(zoomed, animated: false)
    wait { placeView("pier") != nil }
    let old = placeView("ferry")!.annotation!
    let revised = String(decoding: file, as: UTF8.self)
      .replacingOccurrences(of: "-122.394,", with: "-122.39400000001,")
      .replacingOccurrences(of: "pier", with: "second")
    try Data(revised.utf8).write(to: folder.appendingPathComponent("new.json"))
    // Replace the request before the main actor can deliver its result.
    try Data(revised.replacingOccurrences(of: "second", with: "late").utf8)
      .write(to: folder.appendingPathComponent("late.json"))
    try show(nil, "late.json")
    let superseded = (map.view as! MapSurface).files[0]
    try show(nil, "new.json")
    var completed = false
    Task {
      await superseded.load?.value
      completed = true
    }
    wait { completed }
    precondition(superseded.places == nil)
    wait { placeView("second") != nil }
    precondition(placeView("late") == nil && placeView("ferry")?.annotation === old)
    URLProtocol.registerClass(PlacesServer.self)
    defer { URLProtocol.unregisterClass(PlacesServer.self) }
    try show(nil, "https://places.test/pending", cluster: false, color: "#000000")
    func received(_ signal: DispatchSemaphore) {
      var done = false
      wait {
        done = done || signal.wait(timeout: .now()) == .success
        return done
      }
    }
    received(PlacesServer.started)
    camera.setVisibleMapRect(
      zoomed.insetBy(dx: -zoomed.width / 3, dy: -zoomed.height / 3), animated: false)
    wait { placeView("2 places") != nil }
    precondition(red() > 0.9)
    camera.setVisibleMapRect(zoomed, animated: false)
    wait { placeView("second") != nil }
    let path = UUID().uuidString
    let address = "https://places.test/" + path
    try show(nil, address)
    received(PlacesServer.stopped)
    wait { events.contains { $0.contains("unavailable") && $0.contains(path) } }
    precondition(placeView("second") != nil)
    try file.write(to: folder.appendingPathComponent(path))
    try show(MapFilter(property: "kind", values: ["bar"]), address)
    wait { placeView("pier") != nil && placeView("ferry") == nil }
    window.contentView = nil
    map.destroy()
    map.view.layoutSubtreeIfNeeded()
    map.view.additionalSafeAreaInsets.bottom = 34
    precondition(!map.view.needsLayout)

    let half = MKMapRect(x: width / 2, y: 0, width: width / 2, height: width)
    let edge = visible(half)!
    precondition(edge.bounds.west == 0 && edge.bounds.east == 180)
    let crossing = visible(half.offsetBy(dx: width / 4, dy: 0))!
    precondition(crossing.bounds.west == 90 && crossing.bounds.east == -90)
    precondition(visible(world, .zero) == nil)
    precondition(visible(.null) == nil)
    precondition(visible(MKMapRect(x: 0, y: 0, width: 0, height: width)) == nil)
    precondition(visible(world, CGSize(width: CGFloat.greatestFiniteMagnitude, height: 1)) == nil)
    precondition(visible(world, latitude: .nan) == nil)
    precondition(visible(world, longitude: .infinity) == nil)
    let pole = visible(world, latitude: 90.01, longitude: -180.01)!
    precondition(pole.center.latitude == 90 && pole.center.longitude == -180)
  }
}
