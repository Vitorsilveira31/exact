#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

/// Lets the engine measure a field without keeping the field's window alive.
private final class RangeHost: @unchecked Sendable {
  weak var view: SessionView?

  init(_ view: SessionView) { self.view = view }

  func read(_ node: UInt32, _ generation: UInt32, _ range: NSRange) -> CGRect? {
    let read = {
      MainActor.assumeIsolated { () -> CGRect? in
        guard let view = self.view else { return nil }
        // The action that asks is still running, and a layout pass would report to its session.
        let running = view.session
        view.session = nil
        defer { view.session = running }
        return view.rangeFrame(node, generation, range)
      }
    }
    // The action that asks can run on the engine's own thread.
    return Thread.isMainThread ? read() : DispatchQueue.main.sync(execute: read)
  }
}

@MainActor func attachRangeReader(_ view: SessionView, _ session: UnsafeMutableRawPointer) {
  exact_session_read_ranges(
    session, Unmanaged.passRetained(RangeHost(view)).toOpaque(),
    { host, node, generation, start, end, rect in
      guard let host, let rect,
        let box = Unmanaged<RangeHost>.fromOpaque(host).takeUnretainedValue().read(
          node, generation, NSRange(Int(start)..<Int(end)))
      else { return false }
      rect[0] = Double(box.minX)
      rect[1] = Double(box.minY)
      rect[2] = Double(box.width)
      rect[3] = Double(box.height)
      return true
    },
    { host in
      if let host { Unmanaged<RangeHost>.fromOpaque(host).release() }
    })
}

extension NSTextLayoutManager {
  /// The box around the characters of all lines that `range` crosses, without the room that a
  /// line height adds. A browser measures text the same way.
  func frame(of range: NSRange, _ font: (Int) -> PlatformFont?) -> CGRect? {
    guard let content = textContentManager,
      let start = content.location(content.documentRange.location, offsetBy: range.location),
      let end = content.location(start, offsetBy: range.length),
      let span = NSTextRange(location: start, end: end)
    else { return nil }
    ensureLayout(for: span)
    var box = CGRect.null
    enumerateTextSegments(in: span, type: .standard, options: [.upstreamAffinity]) {
      part, line, baseline, _ in
      let at = part.map { content.offset(from: content.documentRange.location, to: $0.location) }
      var line = line
      if let font = font(at ?? range.location) {
        line.origin.y += baseline - font.ascender
        line.size.height = font.ascender - font.descender
      }
      if range.length == 0 { line.size.width = 0 }
      box = box.union(line)
      return true
    }
    return box.isNull ? nil : box
  }
}
