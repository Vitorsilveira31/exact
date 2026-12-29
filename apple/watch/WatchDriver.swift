// LLP 1172.016 E7. Only value snapshots cross from the live session to SwiftUI.
import CoreText
import Foundation

func watchFont(_ size: CGFloat, _ weight: UInt32) -> CTFont {
  let base = CTFontCreateUIFontForLanguage(.system, size, nil)!
  guard weight != 0 && weight != 400 else { return base }
  let weights = [-0.8, -0.6, -0.4, 0, 0.23, 0.3, 0.4, 0.56, 0.62]
  let index = min(8, max(0, (Int(weight) + 50) / 100 - 1))
  let traits = [kCTFontWeightTrait: weights[index]]
  let descriptor = CTFontDescriptorCreateWithAttributes(
    [kCTFontTraitsAttribute: traits] as CFDictionary)
  return CTFontCreateCopyWithAttributes(base, size, nil, descriptor)
}

func measureText(
  _ runs: UnsafePointer<ExactSceneMeasureRun>?, _ count: Int,
  _ paragraph: UnsafePointer<ExactSceneMeasureParagraph>?, _ bytes: UnsafePointer<UInt8>?,
  _ length: Int, _ width: Float, _ out: UnsafeMutablePointer<ExactSceneMetrics>?
) {
  let text = NSMutableAttributedString(string: "")
  let arena = UnsafeBufferPointer(start: bytes, count: length)
  let narrow = width == 0 && width.sign == .minus
  var ascent: CGFloat = 0
  for run in UnsafeBufferPointer(start: runs, count: count) {
    let range = Int(run.text_offset)..<Int(run.text_offset + run.text_count)
    let font = watchFont(CGFloat(run.style.size), run.style.weight)
    ascent = max(ascent, CTFontGetAscent(font))
    // The session appends the language tag after U+FDD1.
    let parts = String(decoding: arena[range], as: UTF8.self).split(
      separator: Character(UnicodeScalar(0xfdd1)!), maxSplits: 1, omittingEmptySubsequences: false)
    var attributes: [NSAttributedString.Key: Any] = [.init(kCTFontAttributeName as String): font]
    if parts.count == 2 { attributes[.init(kCTLanguageAttributeName as String)] = String(parts[1]) }
    var words = String(parts[0])
    if narrow {
      words = String(words.map { $0.isWhitespace ? "\n" : $0 })
    }
    text.append(NSAttributedString(string: words, attributes: attributes))
  }
  let fit = narrow || !width.isFinite ? CGFloat.greatestFiniteMagnitude : CGFloat(width)
  let measured = CTFramesetterSuggestFrameSizeWithConstraints(
    CTFramesetterCreateWithAttributedString(text), CFRange(), nil,
    CGSize(width: fit, height: .greatestFiniteMagnitude), nil)
  let height = ceil(measured.height)
  out?.pointee = ExactSceneMetrics(
    width: Float(ceil(measured.width)), height: Float(height),
    baseline: Float(min(height, ascent)))
}

func watchProgress(_ value: UInt32) -> Double {
  min(1, Double(value) / 1_000_000)
}

struct WatchSize: Equatable, Sendable {
  let width, height, font: Float
}

enum WatchEvent: Sendable {
  case size(WatchSize)
  case press(ExactSceneTarget)
  case shown(ExactSceneAcknowledgement)
  #if WATCH_SYNC
    /// Each state that the phone sent, by name, as the phone saved it.
    case state([String: String])
  #endif
  /// A timer may be due, or the app came to the front.
  case wake
}

/// What the session asks of the watch after a turn.
struct WatchDue: Sendable {
  /// Indices into the plan's haptic kinds.
  var haptics: [UInt8] = []
  /// Milliseconds until the next timer. Infinite when none is set.
  var wait = Double.infinity
  #if WATCH_MODULES
    var requests: [WatchRequest] = []
  #endif
}

/// What the watch plays. It has no impact strengths: each kind but an outcome is a click.
enum WatchCue: Sendable {
  case click, success, notification, failure

  /// `kind` is an index into the plan's haptic kinds.
  init(kind: UInt8) {
    switch kind {
    case 7: self = .success
    case 8: self = .notification
    case 9: self = .failure
    default: self = .click
    }
  }
}

/// watchOS plays nothing while the app is inactive or in the background, so a cue waits.
@MainActor
struct WatchCues {
  private let play: @MainActor (WatchCue) -> Void
  private var waiting: [UInt8] = []
  var active = false { didSet { playWaiting() } }

  init(play: @escaping @MainActor (WatchCue) -> Void) { self.play = play }

  mutating func add(_ kinds: [UInt8]) {
    waiting += kinds
    playWaiting()
  }

  private mutating func playWaiting() {
    guard active else { return }
    for kind in waiting { play(WatchCue(kind: kind)) }
    waiting = []
  }
}

/// The Swift clock that counts the time asleep, in milliseconds.
private let start = ContinuousClock.now
func watchClock() -> Double { start.duration(to: .now) / .milliseconds(1) }

struct WatchItem: Identifiable, Sendable {
  let id: UInt32
  let frame: CGRect
  let rank: Int64
  let title, name: String
  let font: CGFloat
  let weight: UInt32
  let colour: UInt32?
  let symbol: String?
  let progress: Double?
  let target: ExactSceneTarget?
  let enabled: Bool
  let hidden: Bool
}

struct WatchFrame: Sendable {
  let items: [WatchItem]
  let ack: ExactSceneAcknowledgement
}

struct WatchRefusal: Error, CustomStringConvertible {
  let description: String
  init(_ message: String) { description = message }
}

private func string(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
  var length = 0
  let bytes = read(&length)
  return String(decoding: UnsafeBufferPointer(start: bytes, count: length), as: UTF8.self)
}

actor WatchDriver {
  private let plan: URL
  private let measure: ExactStyledMeasure
  private let clock: @convention(c) () -> Double
  private let date: @Sendable () -> Date
  private var session: Session?

  /// `date` is the device's clock. It can be corrected at any time, so the session takes it
  /// before it opens and before each turn that can run a timer.
  init(
    plan: URL, measure: @escaping ExactStyledMeasure,
    clock: @escaping @convention(c) () -> Double = { watchClock() },
    date: @escaping @Sendable () -> Date = { Date() }
  ) {
    self.plan = plan
    self.measure = measure
    self.clock = clock
    self.date = date
  }

  func due() -> WatchDue { session?.due() ?? WatchDue() }

  #if WATCH_MODULES
    func reply(_ reply: WatchReply) throws -> (WatchFrame?, Bool) {
      guard let session else { return (nil, false) }
      return try session.reply(reply)
    }
  #endif

  func send(_ event: WatchEvent) throws -> WatchFrame? {
    if let session { return try session.send(event) }
    guard case .size(let size) = event else {
      throw WatchRefusal("Supply the watch viewport before input.")
    }
    let opened = try Session(
      data: Data(contentsOf: plan), size: size, measure: measure, clock: clock, date: date)
    guard let frame = try opened.take() else {
      throw WatchRefusal("Missing initial scene. Supply a compiled entry with a root view.")
    }
    session = opened
    return frame
  }
}

private final class Session {
  #if WATCH_QUERIES
    private let queries: UnsafeMutableRawPointer?
  #endif
  #if WATCH_MODULES
    private var requests: [WatchRequest] = []
  #endif
  private let raw: UnsafeMutableRawPointer
  private let snapshot: UnsafeMutableRawPointer
  private let date: () -> Date
  private var size: WatchSize

  init(
    data: Data, size: WatchSize, measure: ExactStyledMeasure,
    clock: @escaping @convention(c) () -> Double, date: @escaping () -> Date
  ) throws {
    guard
      let handle = data.withUnsafeBytes({
        exact_session_create_styled(
          $0.bindMemory(to: UInt8.self).baseAddress, $0.count, 1,
          size.width, size.height, size.font, measure, exact_links_create_deferred())
      })
    else { throw WatchRefusal("Cannot open watch session. Check the compiled entry.") }
    #if WATCH_QUERIES
      queries = exact_watch_queries_open()
    #endif
    raw = handle
    snapshot = exact_snapshot_create()
    self.date = date
    self.size = size
    let error = string { exact_session_error(handle, $0) }
    if !error.isEmpty { throw WatchRefusal(error) }
    guard exact_watch_clock(raw, clock), setTime(), exact_session_open(raw, "/", 1) else {
      throw WatchRefusal(string { exact_session_error(raw, $0) })
    }
  }

  deinit {
    #if WATCH_QUERIES
      exact_watch_queries_close(queries)
    #endif
    exact_snapshot_free(snapshot)
    exact_session_free(raw)
  }

  private func setTime() -> Bool {
    // The first use of a time zone is slow, so the time is read last.
    let offset = Double(TimeZone.autoupdatingCurrent.secondsFromGMT(for: date())) / 60
    return exact_watch_time(raw, date().timeIntervalSince1970 * 1000, offset)
  }

  func due() -> WatchDue {
    var haptics: [UInt8] = []
    withUnsafeMutablePointer(to: &haptics) { pointer in
      exact_session_take_haptics(raw, pointer) { context, kind in
        context?.assumingMemoryBound(to: [UInt8].self).pointee.append(kind)
      }
    }
    #if WATCH_MODULES
      defer { requests.removeAll() }
      return WatchDue(haptics: haptics, wait: exact_watch_wait(raw), requests: requests)
    #else
      return WatchDue(haptics: haptics, wait: exact_watch_wait(raw))
    #endif
  }

  func send(_ event: WatchEvent) throws -> WatchFrame? {
    let accepted: Bool
    switch event {
    case .size(let next):
      guard next != size else { return nil }
      accepted = exact_session_resize(raw, next.width, next.height, next.font)
      size = next
    case .press(var target):
      guard exact_snapshot_accepts_target(snapshot, target.node, target.generation) else {
        return nil
      }
      accepted = setTime() && exact_session_press(raw, &target) && exact_session_run(raw)
    case .shown(var ack):
      accepted = exact_session_acknowledge(raw, &ack)
    #if WATCH_SYNC
      case .state(let states):
        let message = Array(states.flatMap { [$0.key, $0.value] }.joined(separator: "\0").utf8)
        // A timer that is overdue runs before the new state can stop it.
        accepted = setTime() && exact_watch_wake(raw)
        if accepted && !exact_session_receive_state(raw, message, message.count) {
          // The watch keeps its own state when it cannot read the phone's.
          NSLog("%@", string { exact_session_error(raw, $0) })
        }
    #endif
    case .wake:
      accepted = setTime() && exact_watch_wake(raw)
    }
    guard accepted else {
      let error = string { exact_session_error(raw, $0) }
      throw WatchRefusal(error.isEmpty ? "Watch turn refused. Reopen the app." : error)
    }
    if case .press = event { return try take(activated: true) }
    return try take()
  }

  #if WATCH_MODULES
    func reply(_ reply: WatchReply) throws -> (WatchFrame?, Bool) {
      guard setTime() else { throw WatchRefusal(string { exact_session_error(raw, $0) }) }
      let (accepted, needsTake) = reply.deliver(raw)
      return (needsTake ? try take() : nil, accepted)
    }
  #endif

  func take(activated: Bool = false) throws -> WatchFrame? {
    #if WATCH_MODULES
      requests += watchRequests(raw, activated: activated)
    #endif
    #if WATCH_QUERIES
      #if WATCH_MODULES
        let answered = withUnsafeMutablePointer(to: &requests) { out in
          exact_watch_queries_run(queries, raw, out) { context, handle in
            guard let context, let handle else { return }
            context.assumingMemoryBound(to: [WatchRequest].self).pointee +=
              watchRequests(handle, activated: false)
          }
        }
      #else
        let answered = exact_watch_queries_run(queries, raw, nil, nil)
      #endif
      guard answered else {
        throw WatchRefusal(string { exact_session_error(raw, $0) })
      }
    #endif
    guard let revision = exact_session_take(raw) else { return nil }
    defer { exact_revision_release(revision) }
    guard exact_snapshot_apply(snapshot, revision) else {
      throw WatchRefusal(string { exact_snapshot_error(snapshot, $0) })
    }
    let header = exact_snapshot_header(snapshot).pointee
    let ack = ExactSceneAcknowledgement(
      session: header.session, revision: header.revision,
      generation: header.generation)
    var count = 0
    let all = exact_snapshot_all(snapshot, &count)
    func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
      exact_snapshot_row(snapshot, table.rawValue, UInt64(id))?.assumingMemoryBound(to: T.self)
        .pointee
    }
    let common = [
      SceneTable.text, .font, .label, .authored, .textstyle, .textcolour,
      .scrollextent, .cliprect, .paintorder,
    ].reduce(UInt64(0)) { $0 | (1 << $1.rawValue) }
    #if WATCH_IMAGES
      let supported =
        common | (1 << SceneTable.imagesource.rawValue)
        | (1 << SceneTable.imagestyle.rawValue)
    #else
      let supported = common
    #endif
    var origins: [UInt32: CGPoint] = [:]
    var buttons = Set<UInt32>()
    var items = [WatchItem]()
    for id in UnsafeBufferPointer(start: all, count: count) {
      let node = exact_snapshot_node(snapshot, id).pointee
      guard exact_snapshot_node_table_mask(snapshot, id) & ~supported == 0 else {
        throw WatchRefusal(
          "Unsupported watch styling at node \(id). Check the entry with exact check ios.")
      }
      let parent = UInt32(exactly: exact_snapshot_parent(snapshot, id))
      let origin = parent.flatMap { origins[$0] } ?? .zero
      let frame = node.frame.offsetBy(dx: origin.x, dy: origin.y)
      origins[id] = frame.origin
      let title: String
      let target: ExactSceneTarget?
      var symbol: String?
      var tint: UInt32?
      var progress: Double?
      var label = id
      switch SceneKind(rawValue: node.kind) {
      case .scroll where node.flags & SceneFlag.pressable == 0:
        // A plain list shares the outer scroll view. Its children keep their layout origins.
        continue
      case .progress:
        let authored: ExactSceneAuthored? = row(id, .authored)
        progress = watchProgress(authored?.value ?? 0)
        title = ""
        target = nil
      #if WATCH_IMAGES
        case .image:
          guard let image: ExactSceneImageSource = row(id, .imagesource), image.kind == 2 else {
            throw WatchRefusal("Use a symbol: image on the watch.")
          }
          title = string {
            exact_snapshot_side_text(snapshot, SceneTable.imagesource.rawValue, UInt64(id), $0)
          }
          symbol = title
          if let style: ExactSceneImageStyle = row(id, .imagestyle), style.tint == 1 {
            tint = style.dark
          }
          target = nil
      #endif
      case .box where node.flags & SceneFlag.pressable == 0:
        continue
      case .text where node.flags & SceneFlag.pressable == 0:
        if let parent, buttons.contains(parent) { continue }
        title = string { exact_snapshot_text(snapshot, id, $0) }
        target = nil
      case .button where node.flags & SceneFlag.pressable != 0:
        // Native buttons consume their text child even when its layout box is empty.
        buttons.insert(id)
        var length = 0
        let children = exact_snapshot_children(snapshot, id, &length)
        guard length == 1, let child = children?.pointee,
          exact_snapshot_node(snapshot, child).pointee.kind == SceneKind.text.rawValue
        else { throw WatchRefusal("Use one text child for watch button \(id).") }
        label = child
        title = string { exact_snapshot_text(snapshot, child, $0) }
        target = ExactSceneTarget(revision: header.revision, node: id, generation: node.generation)
      default:
        throw WatchRefusal(
          "Unsupported watch node \(id). Check the watch entry with exact check ios.")
      }
      let name = string { exact_snapshot_name(snapshot, id, $0) }
      let font = exact_snapshot_font(snapshot, label)?.pointee.size ?? size.font
      let order: ExactScenePaintOrder? = row(id, .paintorder)
      let style: ExactSceneTextStyle? = row(label, .textstyle)
      let colour: ExactSceneTextColour? = row(label, .textcolour)
      items.append(
        WatchItem(
          id: id, frame: frame, rank: order?.rank ?? 0, title: title, name: name,
          font: CGFloat(font), weight: style?.weight ?? 0, colour: tint ?? colour?.dark,
          symbol: symbol,
          progress: progress, target: target,
          enabled: exact_snapshot_accepts_target(snapshot, id, node.generation),
          hidden: exact_snapshot_inert(snapshot, id)))
    }
    return WatchFrame(items: items, ack: ack)
  }
}

#if WATCH_MODULES
  import ExactModules

  extension WatchReply {
    fileprivate func deliver(_ raw: UnsafeMutableRawPointer) -> (accepted: Bool, needsTake: Bool) {
      switch self {
      case .sample(let ticket, let data):
        var changed = false
        let accepted = data.withUnsafeBytes {
          exact_app_modules_publish(
            raw, ticket, $0.bindMemory(to: UInt8.self).baseAddress, $0.count, &changed)
        }
        return (accepted, changed)
      case .finish(let ticket, let success, let data):
        let changed = data.withUnsafeBytes {
          exact_app_modules_reply(
            raw, ticket, success, $0.bindMemory(to: UInt8.self).baseAddress, $0.count)
        }
        return (changed, changed)
      }
    }
  }

  // The driver owns the session pointer. Only copies leave the synchronous callbacks.
  func watchRequests(_ session: UnsafeMutableRawPointer, activated: Bool) -> [WatchRequest] {
    var requests = [WatchRequest]()
    withUnsafeMutablePointer(to: &requests) { out in
      exact_app_modules_take(
        session, out, activated,
        {
          raw, ticket, sessionID, generation, owner, gesture, _, _, name, size, bytes, length in
          guard let raw, let name, let bytes else { return }
          let target = String(
            decoding: UnsafeBufferPointer(start: name, count: size), as: UTF8.self)
          let context = CallContext(
            sessionId: sessionID, generation: generation, owner: owner, requestId: ticket,
            origin: gesture ? .userGesture : .app, userActivation: gesture, foreground: gesture)
          raw.assumingMemoryBound(to: [WatchRequest].self).pointee.append(
            .start(context, target, Data(bytes: bytes, count: length)))
        },
        { raw, ticket in
          raw?.assumingMemoryBound(to: [WatchRequest].self).pointee.append(.cancel(ticket))
        })
    }
    return requests
  }
#endif
