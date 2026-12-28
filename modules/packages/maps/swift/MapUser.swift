import ExactAppModules
import MapKit

/// The accent color of a view in its present appearance.
@MainActor private func accent(of view: ExactNativeView) -> Paint {
  #if os(macOS)
    var color = CGColor.clear
    view.effectiveAppearance.performAsCurrentDrawingAppearance {
      color = NSColor.controlAccentColor.cgColor
    }
    return NSColor(cgColor: color)!
  #else
    return view.tintColor.resolvedColor(with: view.traitCollection)
  #endif
}

private final class Position: MKPointAnnotation {
  var heading: Double?
  var circle: MKCircle?
  var accuracy = 0.0
}

private final class Dot: MKAnnotationView {
  private let cone = CAShapeLayer()
  private let disk = CAShapeLayer()

  func show(_ position: Position) {
    if disk.superlayer == nil {
      frame.size = CGSize(width: 20, height: 20)
      displayPriority = .required
      zPriority = .init(rawValue: 1)
      isEnabled = false
      #if os(macOS)
        wantsLayer = true
        let root = layer!
        setAccessibilityElement(true)
        setAccessibilityRole(.image)
        setAccessibilityLabel(position.title)
      #else
        let root = layer
        isAccessibilityElement = true
        accessibilityTraits = .image
        accessibilityLabel = position.title
      #endif
      root.masksToBounds = false
      root.addSublayer(cone)
      root.addSublayer(disk)
      disk.path = CGPath(ellipseIn: bounds.insetBy(dx: 1.5, dy: 1.5), transform: nil)
      disk.lineWidth = 3
      disk.strokeColor = CGColor(gray: 1, alpha: 1)
      cone.opacity = 0.38
      paint()
    }
    guard let heading = position.heading else {
      cone.path = nil
      return
    }
    let angle = CGFloat(heading - 90) * .pi / 180
    let path = CGMutablePath()
    let center = CGPoint(x: 10, y: 10)
    path.move(to: center)
    path.addArc(
      center: center, radius: 36, startAngle: angle - .pi / 6,
      endAngle: angle + .pi / 6, clockwise: false)
    #if os(macOS)
      var flip = CGAffineTransform(a: 1, b: 0, c: 0, d: -1, tx: 0, ty: 20)
      cone.path = isFlipped ? path : path.copy(using: &flip)
    #else
      cone.path = path
    #endif
  }

  private func paint() {
    disk.fillColor = accent(of: self).cgColor
    cone.fillColor = disk.fillColor
  }

  #if os(macOS)
    override func viewDidChangeEffectiveAppearance() {
      super.viewDidChangeEffectiveAppearance()
      paint()
    }
  #else
    override func traitCollectionDidChange(_ previous: UITraitCollection?) {
      super.traitCollectionDidChange(previous)
      if traitCollection.hasDifferentColorAppearance(comparedTo: previous) { paint() }
    }

    override func tintColorDidChange() {
      super.tintColorDidChange()
      paint()
    }
  #endif
}

final class MapSurface: MapContent {
  private var rejected = false

  override func reject(_ field: String, _ detail: String) throws {
    rejected = true
    try super.reject(field, detail)
  }

  override func apply(_ props: MapInstance.Props) throws {
    let users = props.users ?? []
    if let error = Self.invalid(users) { return try reject("users", error) }
    rejected = false
    try super.apply(props)
    guard !rejected else { return }
    while dots.count > users.count {
      let pin = dots.removeLast()
      map.removeAnnotation(pin)
      if let circle = pin.circle { map.removeOverlay(circle) }
    }
    update(users)
  }

  private var dots = [Position]()

  static func invalid(_ users: [MapUser]) -> String? {
    for item in users {
      let center = item.center
      guard (-90...90).contains(center.latitude), (-180...180).contains(center.longitude) else {
        return "Use degrees within latitude ±90 and longitude ±180."
      }
      if let radius = item.accuracy, !radius.isFinite || radius < 0 {
        return "Set accuracy to a nonnegative distance in meters"
      }
      if let degrees = item.heading, !(0...360).contains(degrees) {
        return "Set heading between 0 and 360 degrees"
      }
    }
    return nil
  }

  private func update(_ users: [MapUser]) {
    for (index, item) in users.enumerated() {
      let new = index == dots.count
      if new { dots.append(Position()) }
      let pin = dots[index]
      let center = item.center
      let moved =
        new || pin.coordinate.latitude != center.latitude
        || pin.coordinate.longitude != center.longitude
      if moved {
        pin.coordinate = .init(latitude: center.latitude, longitude: center.longitude)
      }
      let radius = item.accuracy ?? 0
      if moved || radius != pin.accuracy {
        if let circle = pin.circle { map.removeOverlay(circle) }
        pin.accuracy = radius
        if radius >= .pi * 6371008.8 {
          // Every point is in range. Cover the corners of the projected world too.
          let world = MKMapRect.world
          pin.circle = MKCircle(mapRect: world.insetBy(dx: -world.width, dy: -world.height))
        } else {
          pin.circle = radius > 0 ? MKCircle(center: pin.coordinate, radius: radius) : nil
        }
        if let circle = pin.circle { map.addOverlay(circle) }
      }
      if new {
        pin.title = map.userLocation.title ?? "My location"
        pin.heading = item.heading
        map.addAnnotation(pin)
      } else if pin.heading != item.heading {
        pin.heading = item.heading
        (map.view(for: pin) as? Dot)?.show(pin)
      }
    }
  }

  override func mapView(_ mapView: MKMapView, rendererFor overlay: MKOverlay) -> MKOverlayRenderer {
    guard let circle = overlay as? MKCircle else {
      return super.mapView(mapView, rendererFor: overlay)
    }
    let renderer = MKCircleRenderer(circle: circle)
    renderer.fillColor = accent(of: self).withAlphaComponent(0.15)
    return renderer
  }

  private func paint() {
    for case let circle? in dots.map(\.circle) {
      guard let renderer = map.renderer(for: circle) as? MKCircleRenderer else { continue }
      renderer.fillColor = accent(of: self).withAlphaComponent(0.15)
      renderer.setNeedsDisplay()
    }
  }

  #if os(macOS)
    override func viewDidChangeEffectiveAppearance() {
      super.viewDidChangeEffectiveAppearance()
      paint()
    }
  #else
    override func traitCollectionDidChange(_ previous: UITraitCollection?) {
      super.traitCollectionDidChange(previous)
      if traitCollection.hasDifferentColorAppearance(comparedTo: previous) { paint() }
    }

    override func tintColorDidChange() {
      super.tintColorDidChange()
      paint()
    }
  #endif

  override func mapView(_ mapView: MKMapView, viewFor annotation: MKAnnotation) -> MKAnnotationView?
  {
    guard let pin = annotation as? Position else {
      let view = super.mapView(mapView, viewFor: annotation)
      // The points of a file lie below the position, and markers above it.
      if view?.reuseIdentifier == "dot" { view?.zPriority = .min }
      return view
    }
    let view = Dot(annotation: pin, reuseIdentifier: nil)
    view.show(pin)
    return view
  }
}
