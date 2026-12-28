import UIKit

struct TestIdentifiers {
  #if RESIDENT
    let selected: Bool =
      ((try? loadBundledPlan()).map {
        $0.withUnsafeBytes {
          exact_session_plan_flags($0.bindMemory(to: UInt8.self).baseAddress, $0.count)
        }
      } ?? 0) & 16 != 0
  #endif
  var cursor: OpaquePointer?
  var slots: [UInt32: UInt32] = [:]
  var names: [UInt32: (slot: UInt32, value: String)] = [:]
  #if !ACCESSIBILITY
    var markers: [UInt32: (generation: UInt32, element: UIAccessibilityElement)] = [:]

    mutating func clearMarker(_ id: UInt32) {
      if !markers.isEmpty { markers[id] = nil }
    }
  #else
    @inline(__always) func clearMarker(_ id: UInt32) {}
  #endif
}

#if NAV_CHROME && BACK_GUARDS
  func backIdentifierBar(_: SessionView.Type) -> UINavigationBar.Type? {
    IdentifiedNavigationBar.self
  }

  // UIKit always reports "BackButton" for its own accessibility element. Give
  // automation the same target under the authored name without changing VoiceOver.
  class IdentifiedNavigationBar: UINavigationBar {
    private lazy var back = UIAccessibilityElement(accessibilityContainer: self)

    private var backIdentifier: String? {
      guard let item = topItem, !item.hidesBackButton, backItem != nil,
        let nav = delegate as? UINavigationController, let host = nav.delegate as? SessionView,
        let bindings = ChromeBarCache.attached(to: host)?.backByNode,
        let id = bindings.first(where: { $0.value.controller?.navigationItem === item })?.key,
        let name = host.testIdentifier(id), !name.isEmpty
      else { return nil }
      return name
    }

    // Before iOS 17 there is no separate automation tree. Scope the system
    // button to its bar so tests can still find it by the route's identifier.
    override var accessibilityIdentifier: String? {
      get {
        if #unavailable(iOS 17.0), let backIdentifier { return backIdentifier }
        return super.accessibilityIdentifier
      }
      set { super.accessibilityIdentifier = newValue }
    }

    @available(iOS 17.0, *)
    override var automationElements: [Any]? {
      get {
        guard var elements = super.automationElements else { return nil }
        guard let backIdentifier else { return elements }
        for (index, element) in elements.enumerated() {
          guard let button = element as? UIAccessibilityElement,
            button.accessibilityIdentifier == "BackButton"
          else { continue }
          back.accessibilityIdentifier = backIdentifier
          back.accessibilityLabel = button.accessibilityLabel
          back.accessibilityTraits = button.accessibilityTraits
          back.accessibilityFrame = button.accessibilityFrame
          back.accessibilityActivationPoint = button.accessibilityActivationPoint
          elements[index] = back
          break
        }
        return elements
      }
      set { super.automationElements = newValue }
    }
  }
#else
  typealias IdentifiedNavigationBar = UINavigationBar
#endif

extension SessionView {
  func testIdentifier(_ id: UInt32) -> String? { testIdentifiers.names[id]?.value }

  func projectBackTestIdentifier(_ id: UInt32, native: Bool) {
    views[id]?.accessibilityIdentifier = native ? nil : testIdentifier(id)
  }

  private func viewTestIdentifier(_ id: UInt32, _ identifier: String?) -> String? {
    #if NAV_CHROME
      if chromeOwnsBackTestIdentifier(id) { return nil }
    #endif
    return identifier
  }

  func adoptRecycledTestIdentifier(_ id: UInt32, _ view: UIView) {
    view.accessibilityIdentifier = viewTestIdentifier(id, testIdentifier(id))
  }

  func updateTestIdentifier(_ id: UInt32) {
    let published = testIdentifier(id)
    #if ALERTS
      dialogues.setTestIdentifier(id, published)
    #endif
    #if NAV_CHROME
      updateChromeBarItemTestIdentifier(id, published)
    #endif
    updateTabBarTestIdentifierHook(self, id, published)
    guard let view = views[id] else { return }
    let identifier = viewTestIdentifier(id, published)
    guard view.accessibilityIdentifier != identifier else { return }
    view.accessibilityIdentifier = identifier
    if identifier == nil && snapshot?.role(id) == SceneRole.none {
      setContainerElements(view, nil, forAutomation: true)
    }
  }

  func syncTestIdentifiers(_ session: UnsafeMutableRawPointer) {
    #if RESIDENT
      guard testIdentifiers.selected else { return }
    #endif
    var state = (host: self, pending: [UInt32]())
    let cursor = withUnsafeMutablePointer(to: &state) { ptr in
      exact_session_identifiers(session, testIdentifiers.cursor, ptr) {
        context, slot, id, bytes, count in
        let state = context!.assumingMemoryBound(to: (host: SessionView, pending: [UInt32]).self)
        state.pointee.host.receiveTestIdentifier(slot, id, bytes, count, &state.pointee.pending)
      }
    }
    testIdentifiers.cursor = cursor
    guard !state.pending.isEmpty else { return }
    withHatchApply(self) {
      for id in state.pending {
        guard hatchSessionAlive(self, session) else { break }
        updateTestIdentifier(id)
      }
    }
  }
  private func receiveTestIdentifier(
    _ slot: UInt32, _ id: UInt32, _ bytes: UnsafePointer<UInt8>?, _ count: Int,
    _ pending: inout [UInt32]
  ) {
    let previous =
      bytes == nil
      ? testIdentifiers.slots.removeValue(forKey: slot)
      : testIdentifiers.slots.updateValue(id, forKey: slot)
    if let previous, previous != id || bytes == nil, testIdentifiers.names[previous]?.slot == slot {
      testIdentifiers.names[previous] = nil
      testIdentifiers.clearMarker(previous)
      if pending.last != previous { pending.append(previous) }
    }
    guard let bytes else { return }
    testIdentifiers.names[id] = (
      slot, String(decoding: UnsafeBufferPointer(start: bytes, count: count), as: UTF8.self)
    )
    if pending.last != id { pending.append(id) }
  }
  private func isPublishedUntaggedContainer(_ view: UIView) -> Bool {
    guard let id = UInt32(exactly: view.tag), views[id] === view, let role = snapshot?.role(id)
    else { return false }
    return role == .list || role == .listitem
  }
  func setAutomationElements(
    _ container: NSObject, _ children: @autoclosure () -> [Any]?, modal: NSObject? = nil
  ) {
    setContainerElements(container, children(), forAutomation: true, modal: modal)
  }

  func setContainerElements(
    _ container: NSObject, _ children: [Any]?, forAutomation: Bool, modal: NSObject? = nil
  ) {
    if !forAutomation {
      container.accessibilityElements = children
    } else if #available(iOS 17.0, *) {
      container.automationElements = children.map {
        if let view = container as? UIView { return containerAutomationList(view, $0) }
        return viewlessAutomationList(
          self as UIView, container, $0, modal: modal, publishes: isPublishedUntaggedContainer)
      }
    }
  }
  /// UIKit's automation tree can include a container without adding a VoiceOver stop.
  func identifiedContainer(_ id: UInt32, forAutomation: Bool, children: () -> [Any]) -> [Any]? {
    guard forAutomation, #available(iOS 17.0, *) else { return nil }
    guard let identifier = testIdentifier(id) else { return nil }
    if let view = views[id] {
      testIdentifiers.clearMarker(id)
      return [view] + children()
    }
    #if ACCESSIBILITY
      guard let element = accessObject(id) else { return nil }
    #else
      guard let node = snapshot?.node(id), let (parent, frame) = placement(id) else { return nil }
      // UIKit can read an entry after releasing the array that published it.
      let element: UIAccessibilityElement
      if let held = testIdentifiers.markers[id], held.generation == node.generation {
        element = held.element
        element.accessibilityContainer = parent
      } else {
        element = UIAccessibilityElement(accessibilityContainer: parent)
        testIdentifiers.markers[id] = (node.generation, element)
      }
      element.accessibilityFrameInContainerSpace =
        frame.origin.x.isFinite && frame.origin.y.isFinite && frame.size.width.isFinite
          && frame.size.height.isFinite ? frame : .zero
    #endif
    element.accessibilityIdentifier = identifier
    element.accessibilityLabel = ""
    element.accessibilityTraits = []
    element.accessibilityValue = nil
    element.accessibilityContainerType = .none
    element.accessibilityViewIsModal = false
    element.accessibilityElements = nil
    element.automationElements = nil
    element.isAccessibilityElement = true
    // UIKit tests earlier entries first. A viewless page can cover all of its controls.
    return children() + [element]
  }
}
@MainActor
func accessibilityContainerView(_ object: NSObject) -> UIView? {
  var current: Any? = object
  var seen = Set<ObjectIdentifier>()
  while let element = current as? UIAccessibilityElement,
    seen.insert(ObjectIdentifier(element)).inserted
  {
    current = element.accessibilityContainer
  }
  return current as? UIView
}
private func updateTabBarTestIdentifierHook(_: some UIView, _: UInt32, _: String?) {}
private func withHatchApply<R>(_: some UIView, _ body: () throws -> R) rethrows -> R { try body() }
private func hatchSessionAlive(_: some UIView, _: UnsafeMutableRawPointer) -> Bool { true }
@available(iOS 17.0, *)
@MainActor
@inline(__always)
private func containerAutomationList<T: UIView>(_: T, _ elements: [Any]) -> [Any] { elements }
@available(iOS 17.0, *)
@MainActor
@inline(__always)
private func viewlessAutomationList<T: UIView>(
  _: T,
  _: NSObject,
  _ elements: [Any],
  modal _: NSObject? = nil,
  publishes _: @MainActor (UIView) -> Bool = { _ in false }
) -> [Any] {
  elements
}

#if SNAP && !os(tvOS)
  extension SnapScroll {
    // UIKit leaves a child that has scrolled off out of a view that pages. A row can be one page
    // wide, and the pages that overflow it would go with it. The host tags its own children.
    @available(iOS 17.0, *)
    override var automationElements: [Any]? {
      get {
        guard isPagingEnabled, let shown = super.automationElements else {
          return super.automationElements
        }
        return shown
          + subviews.filter { child in
            child.tag != 0 && !child.isHidden && !shown.contains { $0 as? UIView === child }
          }
      }
      set { super.automationElements = newValue }
    }
  }
#endif
