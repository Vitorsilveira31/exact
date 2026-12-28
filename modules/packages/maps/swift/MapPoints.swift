import MapKit

struct Place: Sendable {
  let id: String
  let x: Double
  let y: Double
  let properties: [String: String]

  struct Invalid: LocalizedError {
    let message: String
    init(_ message: String) { self.message = message }
    var errorDescription: String? { message }
  }

  static func read(_ data: Data) throws -> [Place] {
    typealias Object = [String: Any]
    guard let file = try? JSONSerialization.jsonObject(with: data, options: .fragmentsAllowed)
    else { throw Invalid("This is no JSON file") }
    guard let object = file as? Object, object["type"] as? String == "FeatureCollection",
      let features = object["features"] as? [Any]
    else { throw Invalid("Use a GeoJSON FeatureCollection of points") }
    func number(_ value: Any?) -> Double? {
      guard let n = value as? NSNumber, CFGetTypeID(n) != CFBooleanGetTypeID() else { return nil }
      return n.doubleValue
    }
    var ids = Set<String>()
    return try features.enumerated().map { index, element in
      let at = "Feature \(index + 1)"
      guard let feature = element as? Object, feature["type"] as? String == "Feature",
        let geometry = feature["geometry"] as? Object, geometry["type"] as? String == "Point"
      else { throw Invalid("\(at) is no point") }
      guard let pair = geometry["coordinates"] as? [Any], pair.count >= 2,
        let lon = number(pair[0]), let lat = number(pair[1]),
        abs(lon) <= 180, abs(lat) <= 90
      else { throw Invalid("\(at) needs coordinates in degrees, the longitude first") }
      var id = feature["id"] as? String
      if let n = number(feature["id"]), abs(n) < 9_007_199_254_740_992,
        let integer = Int64(exactly: n)
      {
        id = String(integer)
      }
      guard let id, !id.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
        ids.insert(id).inserted
      else {
        throw Invalid("\(at) needs an id of its own beside its geometry, a text or a whole number")
      }
      let point = MKMapPoint(
        .init(latitude: min(85.05112878, max(-85.05112878, lat)), longitude: lon))
      let properties = feature["properties"] as? Object
      return Place(
        id: id, x: point.x, y: point.y,
        properties: properties?.compactMapValues { $0 as? String } ?? [:])
    }
  }
}

struct Group: Sendable {
  static let minimumScale = MKMapRect.world.size.width / (512 * exp2(22.0))
  let id: String
  var x: Double
  var y: Double
  var count = 1
  var extent = 0.0

  var coordinate: CLLocationCoordinate2D {
    let world = MKMapRect.world.width
    return MKMapPoint(x: x - floor(x / world) * world, y: y).coordinate
  }

  // Keep the first point as the search anchor. Neighboring cells can hold points
  // within the radius even when a grid boundary runs between them.
  static func visible(
    _ places: [Place], rect: MKMapRect, scale: Double, cluster: Bool,
    property: String?, values: Set<String>
  ) -> [Group] {
    struct Cell: Hashable { let x, y: Int }
    guard scale.isFinite, scale > 0 else { return [] }
    let radius = 50 * max(scale, minimumScale)
    let world = MKMapRect.world.size.width
    let center = rect.midX
    let search = rect.insetBy(dx: -2 * radius, dy: -2 * radius)
    // MKMapRect.contains excludes unwrapped points across the date line.
    func contains(_ bounds: MKMapRect, _ x: Double, _ y: Double) -> Bool {
      x >= bounds.minX && x <= bounds.maxX && y >= bounds.minY && y <= bounds.maxY
    }
    var cells = [Cell: [Int]]()
    var anchors = [MKMapPoint]()
    var groups = [Group]()
    for p in places {
      if let property, p.properties[property].map(values.contains) != true { continue }
      let x = p.x + ((center - p.x) / world).rounded() * world
      guard contains(search, x, p.y) else { continue }
      if cluster {
        guard let a = Int(exactly: floor(x / radius)), let b = Int(exactly: floor(p.y / radius)),
          a > Int.min, a < Int.max, b > Int.min, b < Int.max
        else { continue }
        var nearest: Int?
        // MapKit can round the requested span up at zoom 22.
        var distance = scale > minimumScale * 1.000001 ? radius : 0
        for i in (a - 1)...(a + 1) {
          for j in (b - 1)...(b + 1) {
            for index in cells[Cell(x: i, y: j)] ?? [] {
              let d = hypot(anchors[index].x - x, anchors[index].y - p.y)
              if d <= distance {
                nearest = index
                distance = d
              }
            }
          }
        }
        if let index = nearest {
          var group = groups[index]
          group.count += 1
          group.x += (x - group.x) / Double(group.count)
          group.y += (p.y - group.y) / Double(group.count)
          group.extent = max(group.extent, distance)
          groups[index] = group
          continue
        }
        cells[Cell(x: a, y: b), default: []].append(groups.count)
        anchors.append(MKMapPoint(x: x, y: p.y))
      }
      groups.append(Group(id: p.id, x: x, y: p.y))
    }
    return groups.filter { contains(rect, $0.x, $0.y) }
  }
}

private final class Dot: MKPointAnnotation {
  var group: Group
  let color: Paint?
  init(_ group: Group, color: Paint?) {
    self.group = group
    self.color = color
    super.init()
    coordinate = group.coordinate
    title = group.count == 1 ? group.id : "\(group.count) places"
  }
}

@MainActor private func pointColor(_ text: String) throws -> Paint? {
  let color = text.lowercased()
  if color == "accentcolor" { return nil }
  if let single = mapColor(color) { return single }
  let pair = color.dropFirst("light-dark(".count).dropLast().components(separatedBy: ",")
  guard color.hasPrefix("light-dark("), color.hasSuffix(")"), pair.count == 2,
    let light = mapColor(pair[0].trimmingCharacters(in: .whitespacesAndNewlines)),
    let dark = mapColor(pair[1].trimmingCharacters(in: .whitespacesAndNewlines))
  else {
    throw Place.Invalid("Use AccentColor, a hex color or a light-dark() of two for map-points.")
  }
  #if os(macOS)
    return Paint(name: nil) { $0.bestMatch(from: [.darkAqua, .aqua]) == .darkAqua ? dark : light }
  #else
    return Paint { $0.userInterfaceStyle == .dark ? dark : light }
  #endif
}

private final class DotView: MKAnnotationView {
  #if os(macOS)
    override func viewDidChangeEffectiveAppearance() {
      super.viewDidChangeEffectiveAppearance()
      refresh()
    }
  #else
    override func traitCollectionDidChange(_ previousTraitCollection: UITraitCollection?) {
      super.traitCollectionDidChange(previousTraitCollection)
      refresh()
    }
    override func tintColorDidChange() {
      super.tintColorDidChange()
      refresh()
    }
  #endif

  func refresh() {
    guard let dot = annotation as? Dot else { return }
    let n = dot.group.count
    let side: CGFloat = n == 1 ? 18 : n < 100 ? 36 : n < 1000 ? 46 : 58
    let size = CGSize(width: side, height: side)
    func draw(_ context: CGContext, _ color: Paint) {
      let frame = CGRect(origin: .zero, size: size)
      context.setFillColor(color.cgColor)
      context.setStrokeColor(Paint.white.cgColor)
      context.setLineWidth(2)
      context.addEllipse(in: frame.insetBy(dx: 1, dy: 1))
      context.drawPath(using: .fillStroke)
      guard n > 1 else { return }
      var r = CGFloat.zero
      var g = CGFloat.zero
      var b = CGFloat.zero
      color.getRed(&r, green: &g, blue: &b, alpha: nil)
      let ink = 0.299 * r + 0.587 * g + 0.114 * b > 0.63 ? Paint.black : Paint.white
      #if os(macOS)
        let font = NSFont.systemFont(ofSize: 13, weight: .semibold)
      #else
        let font = UIFont.systemFont(ofSize: 13, weight: .semibold)
      #endif
      let text = NSAttributedString(
        string: n < 10000 ? String(n) : "\(n/1000)k",
        attributes: [.font: font, .foregroundColor: ink])
      text.draw(at: CGPoint(x: (side - text.size().width) / 2, y: (side - text.size().height) / 2))
    }
    displayPriority = .required
    #if os(macOS)
      setAccessibilityLabel(dot.title)
      effectiveAppearance.performAsCurrentDrawingAppearance {
        let picture = NSImage(size: size)
        picture.lockFocus()
        draw(
          NSGraphicsContext.current!.cgContext,
          (dot.color ?? .controlAccentColor).usingColorSpace(.sRGB) ?? .systemBlue)
        picture.unlockFocus()
        image = picture
      }
    #else
      isAccessibilityElement = true
      accessibilityLabel = dot.title
      accessibilityTraits = .button
      image = UIGraphicsImageRenderer(size: size).image {
        draw(
          $0.cgContext, (dot.color ?? tintColor ?? .systemBlue).resolvedColor(with: traitCollection)
        )
      }
    #endif
  }
}

@MainActor final class PointFile {
  let url: URL
  var item: MapPoints
  var color: Paint?
  var places: [Place]?
  var previous: PointFile?
  fileprivate var dots = [String: Dot]()
  var load: Task<Void, Never>?
  var draw: Task<Void, Never>?

  init(_ item: MapPoints, _ color: Paint?) throws {
    self.item = item
    self.color = color
    let src = item.src
    if src.hasPrefix("assets/"), !src.contains("\\"),
      !src.split(separator: "/", omittingEmptySubsequences: false).contains(where: {
        ["", ".", ".."].contains($0)
      }),
      let file = Bundle.main.resourceURL?.appendingPathComponent(src)
    {
      url = file
    } else if src.hasPrefix("https://"), let remote = URL(string: src), remote.host != nil {
      url = remote
    } else {
      throw Place.Invalid("Use a file under assets/ or an https:// address for \(src).")
    }
  }

  nonisolated static func read(_ url: URL) async throws -> [Place] {
    if url.isFileURL { return try Place.read(Data(contentsOf: url)) }
    let (data, response) = try await URLSession.shared.data(from: url)
    guard let http = response as? HTTPURLResponse, (200..<300).contains(http.statusCode)
    else { throw URLError(.badServerResponse) }
    try Task.checkCancellation()
    return try Place.read(data)
  }

  func start(_ surface: MapSurface) {
    load = Task { [weak self, weak surface, url] in
      do {
        let places = try await PointFile.read(url)
        guard let self, let surface, !Task.isCancelled else { return }
        if let previous {
          previous.stop()
          dots = previous.dots
          if previous.item.color == item.color { color = previous.color }
          self.previous = nil
        }
        self.places = places
        render(surface)
      } catch {
        guard let self, !Task.isCancelled else { return }
        load = nil
        do {
          try surface?.owner?.emitUnavailable("\(item.src): \(error.localizedDescription)")
        } catch { NSLog("Cannot encode map error: %@", String(describing: error)) }
      }
    }
  }

  func render(_ surface: MapSurface) {
    if let previous { return previous.render(surface) }
    let map = surface.map
    guard let places, !surface.viewport.isEmpty else { return }
    let rect = map.visibleMapRect
    let scale = rect.size.width / surface.viewport.width
    guard scale.isFinite, scale > 0, !rect.isNull else { return }
    let property = item.filter?.property
    let values = Set(item.filter?.values ?? [])
    let cluster = item.cluster == true
    draw?.cancel()
    draw = Task.detached(priority: .userInitiated) { [weak self, weak map] in
      let groups = Group.visible(
        places, rect: rect, scale: scale, cluster: cluster, property: property, values: values)
      await MainActor.run { [weak self, weak map] in
        guard let self, let map, !Task.isCancelled else { return }
        var next = [String: Dot]()
        var add = [Dot]()
        for group in groups {
          if let old = self.dots[group.id], old.color === self.color, old.group.count == group.count
          {
            if old.group.x != group.x || old.group.y != group.y {
              old.coordinate = group.coordinate
            }
            old.group = group
            next[group.id] = self.dots.removeValue(forKey: group.id)
          } else {
            let dot = Dot(group, color: self.color)
            next[group.id] = dot
            add.append(dot)
          }
        }
        map.removeAnnotations(Array(self.dots.values))
        self.dots = next
        map.addAnnotations(add)
      }
    }
  }

  func stop() {
    previous?.stop()
    load?.cancel()
    draw?.cancel()
  }
}

final class MapSurface: MapLayers {
  private(set) var files = [PointFile]()

  override func preparePoints(_ props: MapInstance.Props) throws -> (() -> Void)? {
    let current = Dictionary(uniqueKeysWithValues: files.map { ($0.item.src, $0) })
    let items = props.points ?? []
    var next = [String: PointFile]()
    do {
      for item in items {
        guard next[item.src] == nil else {
          throw Place.Invalid("Give each map-points its own src. Two have \(item.src)")
        }
        if let file = current[item.src], file.item == item {
          next[item.src] = file
        } else {
          next[item.src] = try PointFile(item, pointColor(item.color ?? "AccentColor"))
        }
      }
    } catch {
      try reject("points", error.localizedDescription)
      return nil
    }
    return { [self] in
      // Reclaim a displayed source by name before pairing replacements in order.
      var retained = current
      var unused = [PointFile]()
      for file in files {
        if let previous = file.previous, next[previous.item.src] != nil {
          retained[previous.item.src] = previous
          file.previous = nil
        }
        if next[file.item.src] == nil {
          file.load?.cancel()
          let displayed = file.previous ?? file
          if displayed.places != nil { unused.append(displayed) }
        }
      }
      var previous = unused.makeIterator()
      for item in items {
        let file = next[item.src]!
        if let old = retained[item.src] {
          if old.item != item {
            if old.item.color != item.color { old.color = file.color }
            old.item = item
            old.render(self)
          }
          if old.places == nil && old.load == nil { old.start(self) }
          next[item.src] = old
        } else {
          file.previous = previous.next()
          file.start(self)
        }
      }
      for old in previous {
        old.stop()
        map.removeAnnotations(Array(old.dots.values))
      }
      files = items.map { next[$0.src]! }
    }
  }

  override func regionChanged() {
    for file in files { file.render(self) }
  }

  override func stop() {
    for file in files { file.stop() }
    files.removeAll()
  }

  override func mapView(_ mapView: MKMapView, viewFor annotation: MKAnnotation) -> MKAnnotationView?
  {
    guard let dot = annotation as? Dot else { return super.mapView(mapView, viewFor: annotation) }
    let view =
      mapView.dequeueReusableAnnotationView(withIdentifier: "dot") as? DotView
      ?? DotView(annotation: dot, reuseIdentifier: "dot")
    view.annotation = dot
    view.refresh()
    return view
  }

  override func mapView(_ mapView: MKMapView, didSelect view: MKAnnotationView) {
    guard let dot = view.annotation as? Dot else { return super.mapView(mapView, didSelect: view) }
    mapView.deselectAnnotation(dot, animated: false)
    let group = dot.group
    if group.count == 1 {
      do { try owner?.emitPointpress(group.id) } catch {
        NSLog("Cannot encode point press: %@", String(describing: error))
      }
    } else {
      let scale = max(Group.minimumScale, group.extent / 75)
      focus(MKMapPoint(x: group.x, y: group.y), scale: scale, animated: true)
    }
  }
}
