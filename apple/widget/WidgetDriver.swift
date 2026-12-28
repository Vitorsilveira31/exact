// One settled frame of a widget's plan, as values that SwiftUI can draw (LLP 1126.000 D3).
import UIKit

/// A colour of the light and of the dark appearance, as packed RGBA.
struct WidgetColour: Equatable, Sendable {
  let light, dark: UInt32
}

struct WidgetParagraph: Sendable {
  let text: String
  let font: WidgetFont
  let colour: WidgetColour?
  let style: ExactSceneTextStyle?
  let time: WidgetTime?
}

/// A `time` that the system keeps, so that it goes on while no code runs.
enum WidgetTime: Sendable {
  case relative(Date)
  case timer(Date)
  case countdown(Date)
}

/// A picture of the app's bundle, or a symbol of the system.
struct WidgetPicture: Sendable {
  let source: String
  let symbol: Bool
  let style: ExactSceneImageStyle?
  let weight: UInt32
}

struct WidgetItem: Identifiable, Sendable {
  let id: UInt32
  let frame: CGRect
  let root: Bool
  let paint: ExactScenePaint?
  let paragraph: WidgetParagraph?
  let picture: WidgetPicture?
  /// How much of a `progress` is done, from 0 to 1.
  let progress: Double?
  let target: WidgetTarget
  var link: URL? { target.link }
  let name: String
  let heading, hidden: Bool
}

struct WidgetRefusal: Error, CustomStringConvertible {
  let description: String
  init(_ message: String) { description = message }
}

private func string(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
  var length = 0
  let bytes = read(&length)
  return String(decoding: UnsafeBufferPointer(start: bytes, count: length), as: UTF8.self)
}

private func row<Row>(_ snapshot: UnsafeRawPointer, _ node: UInt32, _ table: SceneTable) -> Row? {
  exact_snapshot_row(snapshot, table.rawValue, UInt64(node))?
    .assumingMemoryBound(to: Row.self).pointee
}

/// Lay out `plan` once at `date`, with the `props` that the app saved or else those of `preview`,
/// and the `choices` of the person or else the defaults.
/// The plan of a Live Activity holds every placement, and `place` is the one to draw.
func widgetFrame(
  plan: Data, props: String? = nil, choices: WidgetSelection = WidgetSelection(), size: CGSize,
  body: CGFloat, date: Date,
  place: Int? = nil
) throws -> [WidgetItem] {
  let handle = plan.withUnsafeBytes {
    exact_session_create_styled(
      $0.bindMemory(to: UInt8.self).baseAddress, $0.count, 1, Float(size.width),
      Float(size.height), Float(body), measureWidgetText, exact_links_create_deferred())
  }
  guard let session = handle else { throw WidgetRefusal("Cannot open the widget's plan.") }
  defer { exact_session_free(session) }
  let refusal = { WidgetRefusal(string { exact_session_error(session, $0) }) }
  let offset = Double(TimeZone.current.secondsFromGMT(for: date)) / 60
  let props = props.map { Array($0.utf8) }
  guard exact_watch_time(session, date.timeIntervalSince1970 * 1000, offset),
    exact_session_open(session, "/", 1),
    props.map({ exact_widget_settle(session, $0, $0.count) }) ?? true,
    choices.apply(session),
    let revision = exact_session_take(session)
  else { throw refusal() }
  defer { exact_revision_release(revision) }
  guard let snapshot = exact_snapshot_create() else { throw refusal() }
  defer { exact_snapshot_free(snapshot) }
  guard exact_snapshot_apply(snapshot, revision) else {
    throw WidgetRefusal(string { exact_snapshot_error(snapshot, $0) })
  }
  return try items(session, snapshot, body, place)
}

private func items(
  _ session: UnsafeMutableRawPointer, _ snapshot: UnsafeMutableRawPointer, _ body: CGFloat,
  _ place: Int?
) throws -> [WidgetItem] {
  var items: [WidgetItem] = []
  func children(_ id: UInt32) -> [UInt32] {
    var count = 0
    let first = exact_snapshot_children(snapshot, id, &count)
    return Array(UnsafeBufferPointer(start: first, count: count))
  }
  func visit(_ id: UInt32, _ origin: CGPoint, root: Bool, hidden: Bool) throws {
    let authored: ExactSceneAuthored? = row(snapshot, id, .authored)
    let state = authored?.state ?? 0
    guard state & ExactSceneAuthored.displayNone == 0 else { return }
    let node = exact_snapshot_node(snapshot, id).pointee
    let drawn: [SceneKind] = [.box, .text, .pressable, .image, .progress]
    guard let kind = SceneKind(rawValue: node.kind), drawn.contains(kind) else {
      throw WidgetRefusal("The widget does not draw node \(id) of kind \(node.kind).")
    }
    let hidden = hidden || state & hiddenState != 0
    let frame = node.frame.offsetBy(dx: origin.x, dy: origin.y)
    items.append(
      WidgetItem(
        id: id, frame: frame, root: root, paint: row(snapshot, id, .paint),
        paragraph: kind == .text ? paragraph(session, snapshot, id, body) : nil,
        picture: picture(snapshot, id),
        progress: kind == .progress ? Double(authored?.value ?? 0) / 1_000_000 : nil,
        target: WidgetTarget(address(snapshot, id)),
        name: string { exact_snapshot_name(snapshot, id, $0) },
        heading: exact_snapshot_role(snapshot, id) == SceneRole.heading.rawValue, hidden: hidden))
    // A positioned box or a coloured symbol is above the boxes beside it.
    let rank = { (row(snapshot, $0, .paintorder) as ExactScenePaintOrder?)?.rank ?? 0 }
    for child in children(id).sorted(by: { rank($0) < rank($1) }) {
      try visit(child, frame.origin, root: false, hidden: hidden)
    }
  }
  var count = 0
  let all = Array(UnsafeBufferPointer(start: exact_snapshot_all(snapshot, &count), count: count))
  for id in all where exact_snapshot_parent(snapshot, id) < 0 {
    // The system draws the ground of a widget and of the Lock Screen, not that of the Island.
    try visit(place.map { children(id)[$0] } ?? id, .zero, root: place ?? 0 == 0, hidden: false)
  }
  return items
}

private func side(_ snapshot: UnsafeRawPointer, _ table: SceneTable, _ id: UInt32) -> String {
  string { exact_snapshot_side_text(snapshot, table.rawValue, UInt64(id), $0) }
}

private func picture(_ snapshot: UnsafeRawPointer, _ id: UInt32) -> WidgetPicture? {
  guard let image: ExactSceneImageSource = row(snapshot, id, .imagesource) else { return nil }
  let text: ExactSceneTextStyle? = row(snapshot, id, .textstyle)
  return WidgetPicture(
    source: side(snapshot, .imagesource, id), symbol: image.kind == 2,
    style: row(snapshot, id, .imagestyle), weight: text?.weight ?? 0)
}

/// iOS gives the link of a widget to the app that has the widget, whatever its scheme.
private func address(_ snapshot: UnsafeRawPointer, _ id: UInt32) -> String? {
  guard let href: ExactSceneHref = row(snapshot, id, .href), href.external == 0 else { return nil }
  return side(snapshot, .href, id)
}

private func paragraph(
  _ session: UnsafeMutableRawPointer, _ snapshot: UnsafeMutableRawPointer, _ id: UInt32,
  _ body: CGFloat
) -> WidgetParagraph {
  let style: ExactSceneTextStyle? = row(snapshot, id, .textstyle)
  let colour: ExactSceneTextColour? = row(snapshot, id, .textcolour)
  let heading: ExactSceneHeading? = row(snapshot, id, .heading)
  let size = heading?.size ?? exact_snapshot_font(snapshot, id)?.pointee.size
  return WidgetParagraph(
    text: string { exact_snapshot_text(snapshot, id, $0) },
    font: WidgetFont(
      size: size.map { CGFloat($0) } ?? body, weight: heading?.weight ?? style?.weight ?? 0,
      family: style?.family ?? 0,
      italic: style?.slant == SceneKernelFontStyle.italic.rawValue,
      tabular: style?.numeric == SceneKernelFontVariantNumeric.tabularnums.rawValue),
    colour: colour.map { WidgetColour(light: $0.light, dark: $0.dark) }, style: style,
    time: time(session, id))
}

private func time(_ session: UnsafeMutableRawPointer, _ node: UInt32) -> WidgetTime? {
  var instant = 0.0
  let kind = exact_widget_time(session, node, &instant)
  let date = Date(timeIntervalSince1970: instant / 1000)
  switch kind {
  case 1: return .relative(date)
  case 2: return .timer(date)
  case 3: return .countdown(date)
  default: return nil
  }
}
