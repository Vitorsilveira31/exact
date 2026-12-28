import UIKit

let groupedSeparatorEnd: CGFloat = 20

func suppressLayerActions(_ layer: CALayer) {}

enum SceneTable: UInt32 { case site, imagesource, href, entry }
struct ExactSceneEntry { var visit: UInt64 }
struct ExactSceneChrome {
  let scroll: UInt32 = 9
  var implicit_backgrounds: UInt32 = 3
}
struct ExactScenePaint {
  var top_left_x: Float = 26
  var background_light: UInt32 = 1
  var background_dark: UInt32 = 2
}
struct ExactSceneHref { var external: UInt32 }
func stringBytes(_ read: (Int) -> String) -> String { read(0) }
func exact_snapshot_side_text(_ scene: Snapshot, _ code: UInt32, _ id: UInt64, _: Int) -> String {
  if code == SceneTable.entry.rawValue { return id == scene.visit ? scene.path : "" }
  return scene.links[id] ?? ""
}
struct ExactSceneImageSource {
  var kind: UInt32
}
enum SceneFlag {
  static let layoutRtl: UInt32 = 1
  static let scrolls: UInt32 = 2
}
enum SceneKind: UInt32 { case box, text, image }
enum SceneState { static let hidden: UInt32 = 1 }

struct ExactSafeAreaInsets { var top, right, bottom, left: Float }
struct ExactSceneSite {
  var node: UInt32 = 0
  let grouped_edges: UInt32
}

struct ExactSceneNode {
  let node: UInt32
  var kind: UInt32
  var flags: UInt32 = 0
  var frame: CGRect
}

enum SceneRole { case none, listitem }
final class Snapshot {
  var windowed = false
  func role(_ id: UInt32) -> SceneRole { id == 11 ? .listitem : .none }
  var raw: Snapshot { self }
  let visit = UInt64.max - 7
  var path = "/one"
  var links: [UInt64: String] = [2: "/one", 3: "/two"]
  var rows: [UInt32] = [2, 3, 4]
  var marks: [UInt32: UInt32] = [2: 1, 3: 1, 4: 1]
  var nodes: [UInt32: ExactSceneNode] = [:]
  var reads = 0
  func children(_ id: UInt32) -> [UInt32] {
    switch id {
    case 9:
      reads += 1
      return windowed ? [12, 11] : [8]
    case 11: return [8]
    case 8: return [1]
    case 1: return rows
    case 19: return marks[19] == 17 ? [2, 20] : [20, 22, 21]
    case 22: return [2]
    case 2: return arrow ? (marks[18] == nil ? [7, 5] : [7, 18, 5]) : [5]
    case 3: return boxed ? [6, 13] : [6, 7]
    case 13: return [7]
    case 4: return [16, 17]
    case 17: return [14]
    case 14: return [15]
    default: return []
    }
  }
  func node(_ id: UInt32) -> ExactSceneNode? { nodes[id] }
  var arrow = false
  var disclosure = "chevron.forward+fill"
  var boxed = false
  var sourceKind: UInt32 = 2
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    switch table {
    case .entry: return nil
    case .href: return links[UInt64(id)].map { _ in ExactSceneHref(external: 0) } as? T
    case .site: return marks[id].map { ExactSceneSite(node: id, grouped_edges: $0) } as? T
    case .imagesource:
      return id == 6 || id == 5 && arrow ? ExactSceneImageSource(kind: sourceKind) as? T : nil
    }
  }
  func parent(_ id: UInt32) -> Int64 { [1: 21, 21: 20, 20: 22, 22: -1][id] ?? 1 }
  func pixelRect(_ rect: CGRect, in parent: Int64) -> CGRect {
    precondition(parent == 1)
    return rect
  }
}

extension GroupedLines {
  @MainActor func apply(
    _ host: SessionView, _ snapshot: Snapshot, _ touched: Set<UInt32>, _ ancestors: Set<UInt32>
  ) {
    apply(host, snapshot, touched, ancestors, [])
  }
}

final class SessionView: UIView {
  var snapshot: Snapshot?
  var entryByNode: [UInt32: ExactSceneEntry] = [:]
  var chromeRow = ExactSceneChrome()
  func chrome(_ id: UInt32) -> ExactSceneChrome? { id == 10 ? chromeRow : nil }
  func currentImageSource(_ scene: Snapshot, _ id: UInt32) -> String {
    id == 5 ? scene.disclosure : "building.columns"
  }
  var backgrounds: [UInt32: UInt32] = [:]
  func style(_ id: UInt32) {
    var paint = ExactScenePaint()
    adjustSidebarPaint(self, id, &paint)
    precondition(
      paint.background_light == 0 ? paint.background_dark == 0 : paint.background_dark == 2)
    backgrounds[id] = paint.background_light
  }
  let groupedLines = GroupedLines()
  var layers: [UInt32: CALayer] = [:]
  var views: [UInt32: UIView] = [:]
  var hiddenRow: UInt32?
  func accessState(_ id: UInt32) -> UInt32 { id == hiddenRow ? SceneState.hidden : 0 }
  func placement(_ id: UInt32) -> (UIView, CGRect)? { nil }
}

final class Guide: UILayoutGuide {
  var width: CGFloat = 270
  override var layoutFrame: CGRect { CGRect(x: 560, y: 0, width: width, height: 400) }
}
final class List: UIScrollView {
  let guide = Guide()
  override var readableContentGuide: UILayoutGuide { guide }
}

@main struct Probe {
  @MainActor static func main() {
    let scene = Snapshot()
    let host = SessionView()
    let card = UIView(frame: CGRect(x: 0, y: 0, width: 362, height: 159))
    host.views[1] = card
    let painter = host.groupedLines
    for id in scene.rows {
      scene.nodes[id] = ExactSceneNode(
        node: id, kind: SceneKind.box.rawValue,
        frame: CGRect(x: 0, y: 53 * Int(id - 2), width: 362, height: 53))
    }
    scene.nodes[5] = ExactSceneNode(
      node: 5, kind: SceneKind.text.rawValue, frame: CGRect(x: 20, y: 16, width: 322, height: 21))
    scene.nodes[6] = ExactSceneNode(
      node: 6, kind: SceneKind.image.rawValue, frame: CGRect(x: 20, y: 16, width: 24, height: 21))
    scene.nodes[7] = ExactSceneNode(
      node: 7, kind: SceneKind.text.rawValue, frame: CGRect(x: 60, y: 16, width: 282, height: 21))
    painter.apply(host, scene, [1, 2, 3, 4], [])
    let shape = card.layer.sublayers!.first as! CAShapeLayer
    @MainActor func check(_ a: Range<Int>?, _ b: Range<Int>?) {
      let path = shape.path!
      for y in [51, 52, 53, 104, 105, 106, 158] {
        for x in 0..<362 {
          let expected = (y == 52 && a?.contains(x) == true) || (y == 105 && b?.contains(x) == true)
          precondition(path.contains(CGPoint(x: CGFloat(x) + 0.5, y: CGFloat(y) + 0.5)) == expected)
        }
      }
    }
    check(20..<342, 60..<342)
    let original = shape.path
    painter.apply(host, scene, [99], [98])
    precondition(shape.path === original)
    scene.sourceKind = 1
    painter.apply(host, scene, [6], [1, 3])
    check(20..<342, 20..<342)
    // The line starts at the marked title, whatever the width of the artwork before it.
    let marked: UInt32 = 1 << 31
    @MainActor func title(_ artwork: Int, _ rtl: Bool) {
      let start = 20 + artwork + 16
      scene.nodes[6]?.frame = CGRect(x: rtl ? 342 - artwork : 20, y: 6, width: artwork, height: 40)
      let words = CGRect(x: rtl ? 20 : start, y: 16, width: 342 - start, height: 21)
      scene.nodes[13] = ExactSceneNode(node: 13, kind: SceneKind.box.rawValue, frame: words)
      scene.nodes[7]?.frame = scene.boxed ? CGRect(origin: .zero, size: words.size) : words
      scene.nodes[3]?.flags = rtl ? SceneFlag.layoutRtl : 0
      painter.apply(host, scene, [7], [3, 1])
      check(20..<342, rtl ? 20..<(362 - start) : start..<342)
    }
    scene.marks[7] = marked
    for boxed in [false, true] {
      scene.boxed = boxed
      for rtl in [false, true] {
        for artwork in [24, 40] { title(artwork, rtl) }
      }
    }
    // The content of a swipe is as wide as its row, and the actions before it move it aside.
    scene.nodes[13]?.frame = CGRect(x: -80, y: 0, width: 362, height: 53)
    scene.nodes[7]?.frame = CGRect(x: 76, y: 16, width: 266, height: 21)
    scene.nodes[3]?.flags = 0
    painter.apply(host, scene, [7], [3, 1])
    check(20..<342, 76..<342)
    scene.boxed = false
    scene.marks[3] = 5
    painter.apply(host, scene, [3], [])
    check(20..<342, nil)
    // A border that only hides a line names its row in the site records and nowhere else.
    for (mark, line) in [(UInt32(1), 76..<342), (5, nil), (1, 76..<342)] {
      scene.marks[3] = mark
      painter.apply(host, scene, [], [], [scene.row(3, .site)!])
      check(20..<342, line)
    }
    scene.marks[4] = 3
    painter.apply(host, scene, [4], [])
    check(20..<342, nil)
    scene.marks[4] = 1
    scene.marks[7] = nil
    scene.nodes[6]?.frame = CGRect(x: 20, y: 16, width: 24, height: 21)
    scene.nodes[7]?.frame = CGRect(x: 60, y: 16, width: 282, height: 21)
    scene.sourceKind = 2
    scene.nodes[3]?.flags = SceneFlag.layoutRtl
    scene.nodes[7]?.frame.origin.x = 20
    painter.apply(host, scene, [7], [1, 3])
    check(20..<342, 20..<302)
    scene.marks[3] = 3
    painter.apply(host, scene, [3], [])
    check(nil, 20..<302)
    scene.marks[3] = 5
    painter.apply(host, scene, [3], [])
    check(20..<342, nil)
    scene.marks[3] = 1
    host.hiddenRow = 3
    painter.apply(host, scene, [3], [])
    check(20..<342, nil)
    host.hiddenRow = nil
    // The list has scrolled 500 points. Its card starts 10 points in and ends 28 points before the
    // list does, and the guide ends 70 points before the list and starts 60 points into it.
    let list = List(frame: CGRect(x: 0, y: 0, width: 400, height: 400))
    list.contentSize = CGSize(width: 2000, height: 400)
    list.contentOffset.x = 500
    host.snapshot = scene
    host.views[20] = list
    host.views[22] = UIScrollView()
    let box = SceneKind.box.rawValue
    scene.nodes[22] = ExactSceneNode(node: 22, kind: box, frame: list.frame)
    scene.nodes[20] = ExactSceneNode(node: 20, kind: box, frame: list.frame)
    scene.nodes[21] = ExactSceneNode(
      node: 21, kind: box, frame: CGRect(x: 4, y: 0, width: 390, height: 159))
    scene.nodes[1] = ExactSceneNode(
      node: 1, kind: box, frame: CGRect(x: 6, y: 0, width: 362, height: 159))
    scene.marks = [2: 1 | 8, 3: 1 | 8, 4: 1]
    painter.apply(host, scene, [2, 3], [])
    check(20..<320, 50..<302)
    list.guide.width -= 20
    refreshReadableLines(host, 22)
    check(20..<320, 50..<302)
    refreshReadableLines(host, 20)
    check(20..<300, 50..<302)
    scene.marks = [2: 1, 3: 1, 4: 1]
    painter.apply(host, scene, [2, 3], [])
    check(20..<342, 20..<302)
    // A full-width action precedes a wrapped swipe cell.
    let (row, frame) = (scene.nodes[4]!, scene.nodes[3]!.frame)
    scene.nodes[4]?.flags = SceneFlag.scrolls
    scene.nodes[4]?.frame = frame
    scene.nodes[16] = ExactSceneNode(
      node: 16, kind: box, frame: CGRect(x: -362, y: 0, width: 362, height: 53))
    scene.nodes[17] = ExactSceneNode(
      node: 17, kind: box, frame: CGRect(origin: .zero, size: frame.size))
    scene.marks[4] = 1 | 8
    scene.marks[14] = 8
    scene.nodes[14] = ExactSceneNode(
      node: 14, kind: box, frame: CGRect(origin: .zero, size: frame.size))
    scene.nodes[15] = ExactSceneNode(
      node: 15, kind: SceneKind.text.rawValue, frame: CGRect(x: 40, y: 16, width: 302, height: 21))
    scene.rows = [2, 4, 3]
    scene.nodes[3]?.frame.origin.y = 200
    painter.apply(host, scene, [1, 2, 3, 4], [])
    check(20..<342, 40..<300)
    scene.marks[4] = 1
    scene.marks[14] = nil
    scene.nodes[3]?.frame = frame
    scene.nodes[4] = row
    scene.rows = [2, 3, 4]
    painter.apply(host, scene, [1, 2, 3, 4], [])
    check(20..<342, 20..<302)
    let fill = CALayer()
    fill.bounds = card.bounds
    host.layers[1] = fill
    for style in [UIUserInterfaceStyle.dark, .light] {
      card.overrideUserInterfaceStyle = style
      paintGroupedLines(host, 1)
      precondition(shape.superlayer === fill)
      precondition(
        shape.fillColor == UIColor.separator.resolvedColor(with: card.traitCollection).cgColor)
    }
    scene.rows = [2]
    painter.apply(host, scene, [1], [])
    precondition(shape.superlayer == nil)
    scene.rows = [2, 3]
    painter.apply(host, scene, [2, 3], [1])
    precondition(fill.sublayers?.count == 1)
    painter.retire(1, false)
    precondition(fill.sublayers?.isEmpty != false)
    scene.marks = [:]
    painter.apply(host, scene, [1, 2, 3], [])
    precondition(fill.sublayers?.isEmpty != false)
    host.snapshot = scene
    var paint = ExactScenePaint()
    precondition(groupedColours(host, 1, paint).0 == nil)
    precondition(groupedSheetGround(host, 1) == nil)
    scene.marks[1] = 32
    let content = UIView()
    content.backgroundColor = groupedSheetGround(host, 1)
    for style in [UIUserInterfaceStyle.light, .dark] {
      for level in [UIUserInterfaceLevel.base, .elevated] {
        let traits = UITraitCollection(traitsFrom: [
          UITraitCollection(userInterfaceStyle: style),
          UITraitCollection(userInterfaceLevel: level),
        ])
        precondition(
          content.backgroundColor?.resolvedColor(with: traits)
            == UIColor.systemGroupedBackground.resolvedColor(with: traits))
      }
    }
    let (ground, none) = groupedColours(host, 1, paint)
    precondition(ground == .systemGroupedBackground && none == nil)
    scene.marks[1] = 64 | 128
    precondition(groupedSheetGround(host, 1) == nil)
    let (surface, edge) = groupedColours(host, 1, paint)
    precondition(surface == .secondarySystemGroupedBackground && edge == .separator)
    paint.background_light = 0
    paint.background_dark = 0
    precondition(groupedColours(host, 1, paint).0 == nil)
    if #available(iOS 26.0, *) {
      scene.nodes[5]?.kind = SceneKind.image.rawValue
      scene.arrow = true
      scene.sourceKind = 2
      scene.marks = [2: 1, 3: 1, 18: 1 << 11]
      let count = UILabel()
      count.text = "128"
      host.views[18] = count
      for id: UInt32 in [2, 3, 5, 6] { host.views[id] = UIView() }
      let home = UIViewController()
      home.view.tag = 10
      home.view.backgroundColor = .red
      home.view.isOpaque = true
      let page = UIViewController()
      page.view.tag = 20
      let primary = UINavigationController(rootViewController: home)
      let detail = UINavigationController(rootViewController: page)
      host.entryByNode[20] = ExactSceneEntry(visit: scene.visit)
      painter.apply(host, scene, [2, 3], [])
      precondition(fill.sublayers?.count == 1)
      refreshSidebar(host, primary, detail, force: false)
      precondition(home.view.backgroundColor == .clear && !home.view.isOpaque)
      precondition(host.backgrounds == [1: 0, 9: 0, 10: 0])
      precondition(fill.sublayers?.isEmpty != false)
      precondition(host.views[5]!.isHidden && !host.views[6]!.isHidden)
      let first = host.views[2]!
      let second = host.views[3]!
      let plate = first.subviews.first
      precondition(plate != nil && first.accessibilityTraits.contains(.selected))
      precondition(count.isHighlighted && count.highlightedTextColor != nil)
      let reads = scene.reads
      painter.apply(host, scene, [9], [10])
      precondition(reads > 0 && scene.reads == reads)
      detail.pushViewController(UIViewController(), animated: false)
      refreshSidebar(host, primary, detail, force: false)
      precondition(first.subviews.first === plate)
      host.chromeRow.implicit_backgrounds = 1
      scene.links[3] = "/one"
      painter.apply(host, scene, [3], [9])
      precondition(host.backgrounds[9] == 1 && host.backgrounds[10] == 0)
      precondition(first.subviews.isEmpty && second.subviews.isEmpty)
      precondition(!count.isHighlighted && count.highlightedTextColor == nil)
      scene.links[2] = "/other"
      painter.apply(host, scene, [2], [9])
      precondition(!first.accessibilityTraits.contains(.selected))
      precondition(second.accessibilityTraits.contains(.selected))
      refreshSidebar(host, primary, nil, force: false)
      precondition(!second.accessibilityTraits.contains(.selected) && second.subviews.isEmpty)
      precondition(home.view.backgroundColor == .red && home.view.isOpaque)
      precondition(host.backgrounds == [1: 1, 9: 1, 10: 1])
      precondition(!host.views[5]!.isHidden && fill.sublayers?.count == 1)

      scene.disclosure = "chevron.forward"
      scene.windowed = true
      refreshSidebar(host, primary, detail, force: true)
      precondition(second.accessibilityTraits.contains(.selected) && host.views[5]!.isHidden)
      refreshSidebar(host, primary, nil, force: false)

      scene.links[2] = "/one"
      scene.links[3] = "/other"
      refreshSidebar(host, primary, detail, force: true)
      precondition(count.isHighlighted)
      for style in [UIUserInterfaceStyle.light, .dark] {
        for contrast in [UIAccessibilityContrast.normal, .high] {
          let traits = first.traitCollection.modifyingTraits {
            $0.listEnvironment = .sidebar
            $0.userInterfaceStyle = style
            $0.accessibilityContrast = contrast
          }
          traits.performAsCurrent {
            var state = UICellConfigurationState(traitCollection: traits)
            state.isSelected = true
            let ink = UIListContentConfiguration.sidebarCell().updated(for: state)
              .secondaryTextProperties.resolvedColor().resolvedColor(with: traits)
            let actual = count.highlightedTextColor?.resolvedColor(with: traits)
            precondition(
              actual == ink, "appearance \(traits) got \(String(describing: actual)), want \(ink)")
          }
        }
      }
      resetInspectorCard(host, 18, count)
      precondition(!count.isHighlighted && count.highlightedTextColor == nil, "recycled count")
      refreshSidebar(host, primary, detail, force: true)
      precondition(count.isHighlighted, "reselected count")
      scene.rows = [19]
      scene.nodes[19] = ExactSceneNode(
        node: 19, kind: SceneKind.box.rawValue, flags: SceneFlag.scrolls, frame: first.bounds)
      for policy: UInt32 in [1 | 16, 1, 1 | 256 | 1 << 11] {
        scene.marks[19] = policy
        refreshSidebar(host, primary, detail, force: true)
        precondition(
          count.isHighlighted && first.accessibilityTraits.contains(.selected), "swipe \(policy)")
      }
      scene.rows = [2, 3]
      scene.marks[18] = nil
      refreshSidebar(host, primary, detail, force: true)
      precondition(!count.isHighlighted && first.accessibilityTraits.contains(.selected))
      refreshSidebar(host, primary, nil, force: false)

      // A single-row card has no separator layer. The view still needs a live system color.
      scene.rows = [2]
      host.layers[1] = nil
      refreshInspectorCards(host, 9)
      precondition(card.subviews.first?.backgroundColor == .secondarySystemGroupedBackground)
      let cardPlate = card.subviews.first!
      precondition(!cardPlate.isUserInteractionEnabled && cardPlate.layer.cornerRadius == 26)
      precondition(host.backgrounds[1] == 0 && host.views[2]?.backgroundColor == nil)
      card.bounds.size.height += 20
      precondition(cardPlate.frame == card.bounds)
      resetInspectorCard(host, 1, card)
      precondition(card.subviews.isEmpty)
      host.style(1)
      precondition(card.subviews.first?.backgroundColor == .secondarySystemGroupedBackground)
      precondition(card.subviews.first === cardPlate && card.subviews.count == 1)
      scene.windowed = false
      refreshInspectorCards(host, 9, force: true)
      precondition(card.subviews.first === cardPlate)
      let attachedReads = scene.reads
      refreshInspectorCards(host, 9)
      painter.apply(host, scene, [9], [10])
      precondition(scene.reads == attachedReads)
      scene.marks.removeAll()
      painter.apply(host, scene, [2], [9])
      precondition(card.subviews.isEmpty && host.backgrounds[1] == 1)
      scene.marks = [2: 1]
      painter.apply(host, scene, [2], [9])
      precondition(card.subviews.first?.backgroundColor == .secondarySystemGroupedBackground)
      refreshInspectorCards(host, 12)
      precondition(card.subviews.isEmpty && host.backgrounds[1] == 1)
      refreshInspectorCards(host, 9)
      precondition(card.subviews.first?.backgroundColor == .secondarySystemGroupedBackground)
      refreshInspectorCards(host, 0)
      precondition(card.subviews.isEmpty && host.backgrounds[1] == 1)
    }
    print("grouped rows passed")
  }
}
