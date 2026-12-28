import ExactAppModules
import MapKit

@main struct PositionWindow {
  @MainActor static func main() throws {
    NSApplication.shared.finishLaunching()
    var events = [String]()
    let map = MapInstance(
      events: ExactNativeEvents(
        emit: { _, text in events.append(text) }, onIntrinsicSize: { _ in }))
    let center = MapCenter(latitude: 37.78, longitude: -122.42)
    let frame = CGRect(x: 0, y: 0, width: 360, height: 300)
    let window = NSWindow(
      contentRect: frame, styleMask: [.titled], backing: .buffered, defer: false)
    window.contentView = map.view
    window.center()
    window.makeKeyAndOrderFront(nil)
    window.becomeKey()
    defer {
      window.orderOut(nil)
      window.contentView = nil
      map.destroy()
    }
    func wait(_ line: UInt = #line, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() && Date() < deadline {
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      precondition(ready(), line: line)
    }
    for (accuracy, heading, valid) in [
      (nil as Double?, nil as Double?, true), (0, 360, true), (12, 80, true),
      (-1, nil, false), (.nan, nil, false), (.infinity, nil, false),
      (nil, 361, false), (nil, -.infinity, false),
    ] {
      let user = MapUser(center: center, accuracy: accuracy, heading: heading)
      precondition((MapSurface.invalid([user]) == nil) == valid)
    }
    let tests = URL(fileURLWithPath: CommandLine.arguments[1])
    let assets = Bundle.main.resourceURL!.appendingPathComponent("assets")
    try FileManager.default.createDirectory(at: assets, withIntermediateDirectories: true)
    try Data(contentsOf: tests.appendingPathComponent("places/assets/places.geojson"))
      .write(to: assets.appendingPathComponent("places.geojson"))
    try Data(contentsOf: tests.appendingPathComponent("places/assets/cafe.png"))
      .write(to: assets.appendingPathComponent("cafe.png"))
    let line = MapPolyline(
      id: "metro", coordinates: [center, MapCenter(latitude: 37.79, longitude: -122.4)],
      color: "#d42e12", width: 6, zIndex: 1)
    let marker = MapMarker(id: "flat", coordinate: center, label: "$249")
    let picture = MapMarker(
      id: "cafe", coordinate: center, label: "Café", image: "assets/cafe.png")
    func locate(_ longitude: Double, _ radius: Double?, _ heading: Double?) throws {
      let user = MapUser(
        center: .init(latitude: 37.78, longitude: longitude), accuracy: radius, heading: heading)
      try map.update(
        .init(
          center: center, zoom: 12, cameraPaddingBottom: nil, mapType: nil,
          polylines: [line], polygons: nil, markers: [marker, picture],
          points: [MapPoints(src: "assets/places.geojson")], users: [user]))
    }
    try locate(-122.42, 400, 90)
    map.view.layoutSubtreeIfNeeded()
    let camera = map.view.subviews.compactMap { $0 as? MKMapView }.first!
    let name = camera.userLocation.title!
    func shown(_ name: String) -> MKAnnotationView? {
      window.displayIfNeeded()
      CATransaction.flush()
      return camera.annotations.compactMap { camera.view(for: $0) }.first {
        $0.accessibilityLabel() == name && $0.window === window && !$0.isHidden
      }
    }
    func position() -> CGFloat? {
      shown(name).map { $0.convert($0.bounds, to: camera).midX }
    }
    /// Where the middle of the cone lies in the window, from the middle of the dot.
    func cone() -> CGVector? {
      let dot = shown(name)!
      guard let path = (dot.layer!.sublayers!.first as! CAShapeLayer).path else { return nil }
      let box = path.boundingBox
      let middle = dot.convert(CGPoint(x: box.midX, y: box.midY), to: nil)
      let start = dot.convert(CGPoint(x: dot.bounds.midX, y: dot.bounds.midY), to: nil)
      return CGVector(dx: middle.x - start.x, dy: middle.y - start.y)
    }
    wait { position().map { abs($0 - camera.bounds.midX) < 2 } == true }
    precondition(!camera.showsUserLocation)
    precondition(camera.overlays.count == 2 && (camera.overlays[1] as? MKCircle)?.radius == 400)
    let circle = camera.overlays[1]
    wait { shown("7") != nil && shown("$249") != nil }
    let dot = shown(name)!
    precondition(shown("7")!.zPriority.rawValue < dot.zPriority.rawValue)
    for name in ["$249", "Café"] {
      precondition(dot.zPriority.rawValue < shown(name)!.zPriority.rawValue, name)
    }
    // The accent of a Mac can be the same in both appearances. The circle has to read it again.
    let tint = camera.renderer(for: circle) as! MKCircleRenderer
    let disk = dot.layer!.sublayers![1] as! CAShapeLayer
    window.appearance = NSAppearance(named: .aqua)
    tint.fillColor = .red
    window.appearance = NSAppearance(named: .darkAqua)
    wait { tint.fillColor?.withAlphaComponent(1).cgColor == disk.fillColor }
    precondition(tint.fillColor?.alphaComponent == 0.15)
    for (heading, x, y) in [(90.0, 1.0, 0.0), (0, 0, 1), (180, 0, -1), (270, -1, 0), (360, 0, 1)] {
      try locate(-122.42, 400, heading)
      let cone = cone()!
      precondition(cone.dx * x + cone.dy * y > 10, "\(heading) \(cone)")
      precondition(abs(cone.dx * y) + abs(cone.dy * x) < 1, "\(heading) \(cone)")
    }
    // A new heading leaves the accuracy circle in place.
    precondition(camera.overlays.count == 2 && camera.overlays[1] === circle)
    try locate(-122.42, 400, nil)
    precondition(cone() == nil)
    let start = position()!
    let rect = camera.visibleMapRect
    try locate(-122.41, nil, nil)
    wait { position().map { $0 > start + 50 } == true }
    let after = camera.visibleMapRect
    precondition(
      camera.overlays.count == 1 && after.minX == rect.minX && after.minY == rect.minY
        && after.width == rect.width && after.height == rect.height)
    try locate(-122.3, 100, 361)
    precondition(
      events.last!.contains("heading") && dot.annotation!.coordinate.longitude == -122.41)
    try map.setProps(["center": #"{"latitude":37.78,"longitude":-122.42}"#, "zoom": "12"])
    precondition(camera.annotations.isEmpty)
  }
}
