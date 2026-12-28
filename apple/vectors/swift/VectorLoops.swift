// The loops of a drawing. The record holds the nodes of each element inside a
// loop once. A view copies them for every such element in the scene.
import QuartzCore

/// One element of a drawing in the scene. A parent comes before its children.
public struct VectorPart {
  let id: UInt32
  let parent: Int64
  /// Counted from the site of the drawing.
  let site: UInt32

  public init(id: UInt32, parent: Int64, site: UInt32) {
    (self.id, self.parent, self.site) = (id, parent, site)
  }
}

/// A row in the record of a view, and the element of the scene that supplies it.
public struct VectorSupply {
  public let row: Int
  public let what: UInt8
  /// The shape that a bound outline or metric changes.
  public let shape: Int?
  public let part: UInt32
  /// Whether the row has no value yet.
  public let isNew: Bool
}

/// The nodes and the rows that the record holds for one element inside a loop.
struct VectorTemplate {
  let nodes: Range<Int>
  let rows: Range<Int>
}

struct VectorCopies {
  struct Copy {
    let site: UInt32
    let parent: Int64
    let nodes: Range<Int>
    let rows: Range<Int>
  }
  /// By the element in the scene.
  private var shown: [UInt32: Copy] = [:]
  /// The first node of each copy in a group, in the order of the scene.
  private(set) var order: [Int: [Int]] = [:]
  /// How much the record came with.
  private var first: (nodes: Int, rows: Int)?
  /// Places in the record that a copy has left, by site.
  private var free: [UInt32: [Copy]] = [:]
  private(set) var added: [Copy] = []
  private(set) var removed: [Copy] = []
  /// The groups whose copies are others, or in another order, than before.
  private(set) var changed: [Int] = []
  /// By node, for a view that makes all its layers again.
  var all: [Copy] { shown.values.sorted { $0.nodes.lowerBound < $1.nodes.lowerBound } }

  /// Whether a node of the record is, or was, a copy.
  func has(_ node: Int) -> Bool { node >= first?.nodes ?? .max }

  /// Adds and removes copies until each element of the scene has its own.
  mutating func follow(_ scene: [VectorPart], in record: inout VectorRecord) {
    let before = order
    first = first ?? (record.nodes.count, record.rows.count)
    var left = shown
    (added, removed) = ([], [])
    shown.removeAll(keepingCapacity: true)
    order.removeAll(keepingCapacity: true)
    for part in scene {
      guard let template = record.parts[part.site] else { continue }
      let group = UInt32(exactly: part.parent).flatMap { shown[$0]?.nodes.lowerBound }
      guard let parent = group ?? record.nodes[template.nodes.lowerBound].parent else { continue }
      if let old = left[part.id], old.site == part.site,
        record.nodes[old.nodes.lowerBound].parent == parent
      {
        shown[part.id] = left.removeValue(forKey: part.id)
      } else {
        let copy = place(part, template, in: &record)
        shown[part.id] = copy
        fill(copy, template, parent, in: &record)
        added.append(copy)
      }
      order[parent, default: []].append(shown[part.id]!.nodes.lowerBound)
    }
    removed = Array(left.values)
    for copy in removed { free[copy.site, default: []].append(copy) }
    changed = order.keys.filter { before[$0] != order[$0] }
  }

  /// Removes the layers of old copies, makes those of `new` ones and puts all in the scene's order.
  func arrange(_ layers: inout [CALayer], new: [Copy], make: (Int) -> CALayer) {
    for copy in removed where copy.nodes.upperBound <= layers.count {
      layers[copy.nodes.lowerBound].removeFromSuperlayer()
      for node in copy.nodes { layers[node] = CALayer() }
    }
    for copy in new {
      while layers.count < copy.nodes.upperBound { layers.append(CALayer()) }
      for node in copy.nodes {
        layers[node] = make(node)
        if node > copy.nodes.lowerBound { layers[copy.nodes.lowerBound].addSublayer(layers[node]) }
      }
    }
    for group in new.count == shown.count ? Array(order.keys) : changed {
      var placed = layers[group].sublayers ?? []
      for (place, node) in order[group]!.enumerated() {
        let layer = layers[node]
        if place < placed.count && placed[place] === layer { continue }
        layers[group].insertSublayer(layer, at: UInt32(place))
        placed.removeAll { $0 === layer }
        placed.insert(layer, at: place)
      }
    }
  }

  /// The rows of the drawing, then those of each copy.
  func supplies(_ scene: [VectorPart], _ record: VectorRecord) -> [VectorSupply] {
    func supply(_ row: Int, _ part: UInt32, _ isNew: Bool) -> VectorSupply {
      VectorSupply(
        row: row, what: record.rows[row].what, shape: record.boundShapes[row], part: part,
        isNew: isNew)
    }
    var elements: [UInt32: UInt32] = [:]
    for part in scene where shown[part.id] == nil { elements[part.site] = part.id }
    let own = record.rows.indices.prefix(first?.rows ?? .max).filter {
      record.parts[record.rows[$0].site] == nil
    }
    let new = Set(added.map(\.nodes.lowerBound))
    return own.map { supply($0, elements[record.rows[$0].site] ?? .max, false) }
      + scene.flatMap { part in
        shown[part.id].map { copy in
          copy.rows.map { supply($0, part.id, new.contains(copy.nodes.lowerBound)) }
        } ?? []
      }
  }

  private mutating func place(
    _ part: VectorPart, _ template: VectorTemplate, in record: inout VectorRecord
  ) -> Copy {
    let old = free[part.site]?.popLast()
    let nodes = old?.nodes.lowerBound ?? record.nodes.count
    let rows = old?.rows.lowerBound ?? record.rows.count
    if old == nil {
      record.nodes += record.nodes[template.nodes]
      record.rows += record.rows[template.rows]
      for row in template.rows {
        record.boundShapes[row - template.rows.lowerBound + rows] = record.boundShapes[row].map {
          $0 - template.nodes.lowerBound + nodes
        }
      }
    }
    return Copy(
      site: part.site, parent: part.parent, nodes: nodes..<nodes + template.nodes.count,
      rows: rows..<rows + template.rows.count)
  }

  private func fill(
    _ copy: Copy, _ template: VectorTemplate, _ parent: Int, in record: inout VectorRecord
  ) {
    for (index, source) in zip(copy.nodes, template.nodes) {
      var node = record.nodes[source]
      node.parent = index == copy.nodes.lowerBound ? parent : copy.nodes.lowerBound
      if let shape = node.shape {
        node.shape?.fill = paint(shape.fill, copy, record)
        node.shape?.stroke = paint(shape.stroke, copy, record)
      }
      #if VECTOR_GRADIENTS
        if let stops = node.gradient?.stops {
          node.gradient?.stops = stops.map { ($0.opacity, paint($0.paint, copy, record)) }
        }
      #endif
      record.nodes[index] = node
    }
  }

  /// A row's paint comes from the row of this copy, or of the group around it that declares it.
  private func paint(_ paint: VectorPaint, _ copy: Copy, _ record: VectorRecord) -> VectorPaint {
    guard case .row(let row) = paint else { return paint }
    var owner: Copy? = copy
    while let copy = owner {
      if let rows = record.parts[copy.site]?.rows, rows.contains(row) {
        return .row(row - rows.lowerBound + copy.rows.lowerBound)
      }
      owner = UInt32(exactly: copy.parent).flatMap { shown[$0] }
    }
    return .row(row)
  }
}

extension VectorRecord {
  public var hasLoops: Bool { !parts.isEmpty }

  func isTemplate(_ node: Int) -> Bool {
    parts.values.contains { $0.nodes.contains(node) }
  }
}
