import AppIntents
import ExactAppModules

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

final class ProbeModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Probe.tag: Probe.factory { _, events in Probe(events: events) }]
  }
}

/// Asks every provider in the window for its selected entities, and for those that this view
/// covers with their places in the window.
final class Probe: LocalProbe_EntityProbe {
  private let anchor = ExactNativeView()
  override var view: ExactNativeView { anchor }

  override func perform(_ command: Command) throws {
    guard #available(iOS 18.4, macOS 15.4, *) else { throw CancellationError() }
    var root: ExactNativeView = anchor
    while let parent = root.superview { root = parent }
    let selected = elements(in: root) { _ in .selected }.filter(\.1.state.isSelected)
    let visible = elements(in: root) { [anchor] in
      .visible(rect: $0.convert(anchor.bounds, from: anchor))
    }
    try emitAnswered(selected.map(\.1.identifier.identifier).sorted().joined(separator: ","))
    let places = visible.map { view, element in
      let place = view.convert(element.bounds, to: root)
      let numbers = [place.minX, place.minY, place.width, place.height].map { Int($0.rounded()) }
      let mark = element.state.isSelected ? " selected" : ""
      return "\(element.identifier.identifier)\(mark) \(numbers)"
    }
    try emitLocated(places.joined(separator: ";"))
  }
}

@available(iOS 18.4, macOS 15.4, *)
@MainActor private func elements(
  in view: ExactNativeView,
  _ request: (ExactNativeView) -> AppEntityUIElementsContext.ElementsRequest
) -> [(ExactNativeView, AppEntityUIElement)] {
  let own =
    view.appEntityUIElementProvider.map { provider in
      withRequest(request(view), view.bounds) { provider(view, $0) }
    } ?? []
  return own.map { (view, $0) } + view.subviews.flatMap { elements(in: $0, request) }
}

/// AppIntents has no public initializer for the context it passes to a provider.
/// Clear its storage, then set the public fields at the offsets the system reports.
@available(iOS 18.4, macOS 15.4, *)
@MainActor private func withRequest<R>(
  _ request: AppEntityUIElementsContext.ElementsRequest, _ bounds: CGRect,
  _ body: (AppEntityUIElementsContext) -> R
) -> R {
  typealias Context = AppEntityUIElementsContext
  let layout = MemoryLayout<Context>.self
  let raw = UnsafeMutableRawPointer.allocate(
    byteCount: layout.stride, alignment: layout.alignment)
  defer { raw.deallocate() }
  raw.initializeMemory(as: UInt8.self, repeating: 0, count: layout.stride)
  (raw + layout.offset(of: \.bounds)!).storeBytes(of: bounds, as: CGRect.self)
  (raw + layout.offset(of: \.requests)!).initializeMemory(
    as: Set<Context.ElementsRequest>.self, to: [request])
  let context = raw.assumingMemoryBound(to: Context.self)
  defer { context.deinitialize(count: 1) }
  return body(context.pointee)
}
