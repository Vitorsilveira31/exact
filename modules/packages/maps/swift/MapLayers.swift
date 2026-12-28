import MapKit

#if os(macOS)
  typealias Paint = NSColor
  typealias Picture = NSImage
#else
  typealias Paint = UIColor
  typealias Picture = UIImage
#endif

extension MapCenter {
  fileprivate var point: CLLocationCoordinate2D { .init(latitude: latitude, longitude: longitude) }
}

func mapColor(_ hex: String) -> Paint? {
  guard hex.first == "#", [7, 9].contains(hex.utf8.count),
    hex.dropFirst().allSatisfy(\.isHexDigit),
    let rgba = UInt32(hex.dropFirst() + (hex.count == 7 ? "ff" : ""), radix: 16)
  else { return nil }
  func byte(_ shift: Int) -> CGFloat { CGFloat((rgba >> shift) & 255) / 255 }
  return Paint(red: byte(24), green: byte(16), blue: byte(8), alpha: byte(0))
}

private struct Path: Equatable {
  let id: String
  var key: String { (fill == nil ? "line:" : "area:") + id }
  let coordinates: [MapCenter]
  let stroke: String
  let fill: String?
  let width: Double

  func renderer() -> MKOverlayPathRenderer? {
    let points = coordinates.map(\.point)
    guard let stroke = mapColor(stroke), width > 0, width.isFinite,
      points.allSatisfy(CLLocationCoordinate2DIsValid),
      let first = coordinates.first, let second = coordinates.first(where: { $0 != first }),
      fill == nil || coordinates.contains(where: { $0 != first && $0 != second })
    else { return nil }
    let result: MKOverlayPathRenderer
    if let fill {
      guard let paint = mapColor(fill) else { return nil }
      result = MKPolygonRenderer(polygon: MKPolygon(coordinates: points, count: points.count))
      result.fillColor = paint
    } else {
      result = MKPolylineRenderer(polyline: MKPolyline(coordinates: points, count: points.count))
    }
    (result.overlay as? MKShape)?.title = key
    result.strokeColor = stroke
    result.lineWidth = width
    return result
  }
}

extension MapMarker {
  fileprivate var caption: String {
    let text = label.trimmingCharacters(in: .whitespacesAndNewlines)
    return text.isEmpty ? id : text
  }
}

/// An SF Symbol, or a file of the app. One pixel is one point, or a half or a third of one if the
/// name ends in `@2x` or `@3x`.
private func picture(_ name: String) -> Picture? {
  if name.hasPrefix("symbol:sf/") {
    let symbol = String(name.dropFirst("symbol:sf/".count))
    #if os(macOS)
      return NSImage(systemSymbolName: symbol, accessibilityDescription: nil)
    #else
      return UIImage(systemName: symbol)
    #endif
  }
  guard name.hasPrefix("assets/"), !name.split(separator: "/").contains(".."),
    let file = Bundle.main.resourceURL?.appendingPathComponent(name)
  else { return nil }
  #if os(macOS)
    guard let image = NSImage(contentsOf: file), let pixels = image.representations.first else {
      return nil
    }
    let stem = file.deletingPathExtension().lastPathComponent
    let scale: CGFloat = stem.hasSuffix("@3x") ? 3 : stem.hasSuffix("@2x") ? 2 : 1
    image.size = NSSize(
      width: CGFloat(pixels.pixelsWide) / scale, height: CGFloat(pixels.pixelsHigh) / scale)
    return image
  #else
    return UIImage(contentsOfFile: file.path)
  #endif
}

private final class Pin: MKPointAnnotation {
  let id: String
  var item: MapMarker
  init(_ item: MapMarker) {
    (id, self.item) = (item.id, item)
    super.init()
    coordinate = item.coordinate.point
    title = item.caption
  }
}

class MapLayers: MapCamera {
  private var paths: [String: (Path, MKOverlayPathRenderer)] = [:]
  private var pins: [String: Pin] = [:]
  private var pictures: [String: Picture] = [:]
  /// The offset at which the point of a system pin is on its place.
  private var pinOffset = CGPoint.zero

  func preparePoints(_ props: MapInstance.Props) throws -> (() -> Void)? { {} }

  override func apply(_ props: MapInstance.Props) throws {
    let areas = (props.polygons ?? []).map {
      (
        $0.zIndex,
        Path(
          id: $0.id, coordinates: $0.coordinates, stroke: $0.color, fill: $0.fillColor,
          width: $0.width)
      )
    }
    let lines = (props.polylines ?? []).map {
      (
        $0.zIndex,
        Path(
          id: $0.id, coordinates: $0.coordinates, stroke: $0.color, fill: nil,
          width: $0.width)
      )
    }
    let ordered = (areas + lines).sorted { $0.0 < $1.0 }.map(\.1)
    var next: [String: (Path, MKOverlayPathRenderer)] = [:]
    var markers: [String: Pin] = [:]
    for item in ordered {
      guard !item.id.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
        next[item.key] == nil
      else {
        return try reject("id", "Use unique, nonempty overlay IDs.")
      }
      if let old = paths[item.key], old.0 == item {
        next[item.key] = old
      } else if let renderer = item.renderer() {
        next[item.key] = (item, renderer)
      } else {
        return try reject(item.id, "Check \(item.id) coordinates, hex colors and positive width.")
      }
    }
    var pictures = self.pictures
    for item in props.markers ?? [] {
      guard !item.id.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
        markers[item.id] == nil,
        CLLocationCoordinate2DIsValid(item.coordinate.point)
      else {
        return try reject("markers", "Give each marker a unique ID and valid coordinates.")
      }
      guard [item.offsetX, item.offsetY].allSatisfy({ $0?.isFinite != false }),
        item.collisionPriority.map((0...999).contains) != false
      else {
        return try reject("markers", "Use a collisionPriority from 0 to 999 and finite offsets.")
      }
      if let name = item.image, pictures[name] == nil {
        guard let image = picture(name) else {
          return try reject("markers", "Add \(name) to the app, or name an SF Symbol.")
        }
        pictures[name] = image
      }
      markers[item.id] = pins[item.id] ?? Pin(item)
    }

    guard let commit = try preparePoints(props) else { return }
    try super.apply(props)
    self.pictures = pictures
    commit()
    let old = map.overlays
    let overlays = ordered.map { next[$0.key]!.1.overlay }
    paths = next
    for change in overlays.map(ObjectIdentifier.init).difference(
      from: old.map(ObjectIdentifier.init))
    {
      switch change {
      case .remove(let index, _, _): map.removeOverlay(old[index])
      case .insert(let index, _, _): map.insertOverlay(overlays[index], at: index)
      }
    }
    for (id, pin) in pins where markers[id] == nil { map.removeAnnotation(pin) }
    for item in props.markers ?? [] {
      let pin = markers[item.id]!
      if pins[item.id] == nil {
        map.addAnnotation(pin)
      } else {
        if pin.coordinate.latitude != item.coordinate.latitude
          || pin.coordinate.longitude != item.coordinate.longitude
        {
          pin.coordinate = item.coordinate.point
        }
        if pin.title != item.caption { pin.title = item.caption }
        let old = pin.item
        pin.item = item
        // A pin and a picture are views of different classes. MapKit separates only views that
        // had a priority when they were added.
        if (old.image == nil) != (item.image == nil)
          || old.collisionPriority == nil && item.collisionPriority != nil
        {
          map.removeAnnotation(pin)
          map.addAnnotation(pin)
        } else if old != item, let view = map.view(for: pin) {
          show(item, in: view)
        }
      }
    }
    pins = markers
  }

  @objc func mapView(_ mapView: MKMapView, rendererFor overlay: MKOverlay) -> MKOverlayRenderer {
    guard let key = (overlay as? MKShape)?.title, let path = paths[key], path.1.overlay === overlay
    else { return MKOverlayRenderer(overlay: overlay) }
    return path.1
  }

  @objc func mapView(_ mapView: MKMapView, viewFor annotation: MKAnnotation) -> MKAnnotationView? {
    guard let pin = annotation as? Pin else { return nil }
    let kind = pin.item.image == nil ? "pin" : "picture"
    if let view = mapView.dequeueReusableAnnotationView(withIdentifier: kind) {
      view.annotation = pin
      show(pin.item, in: view)
      return view
    }
    let make = pin.item.image == nil ? MKMarkerAnnotationView.self : MKAnnotationView.self
    let view = make.init(annotation: pin, reuseIdentifier: kind)
    if let marker = view as? MKMarkerAnnotationView {
      marker.titleVisibility = .visible
      pinOffset = marker.centerOffset
    }
    show(pin.item, in: view)
    return view
  }

  private func show(_ item: MapMarker, in view: MKAnnotationView) {
    var offset = pinOffset
    if let image = item.image.flatMap({ pictures[$0] }) {
      if view.image !== image { view.image = image }
      offset = CGPoint(x: 0, y: item.anchor == .bottom ? -image.size.height / 2 : 0)
    }
    offset.x += item.offsetX ?? 0
    offset.y += item.offsetY ?? 0
    if view.centerOffset != offset { view.centerOffset = offset }
    // MapKit hides a view that one with a higher priority covers, and never a required one.
    view.displayPriority =
      item.collisionPriority.map { .init(Float($0)) } ?? .required
    let title = item.title?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
    let name = title.isEmpty ? item.caption : title
    #if os(macOS)
      view.setAccessibilityLabel(name)
    #else
      view.accessibilityLabel = name
    #endif
  }

  @objc func mapView(_ mapView: MKMapView, didSelect view: MKAnnotationView) {
    guard let pin = view.annotation as? Pin, pins[pin.id] === pin else { return }
    mapView.deselectAnnotation(pin, animated: false)
    do { try owner?.emitMarkerpress(pin.id) } catch {
      NSLog("Cannot encode marker press: %@", String(describing: error))
    }
  }
}
