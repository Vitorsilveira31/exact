import AppKit
import ExactAppModules

final class DesktopWindowModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [RoutePanel.tag: RoutePanel.factory { RoutePanel(owner: $0, events: $1) }]
  }

  fileprivate var names = Set<String>()
}

private final class RouteContainer: NSView {
  override func willRemoveSubview(_ subview: NSView) {
    window?.orderOut(nil)
    super.willRemoveSubview(subview)
  }
}

private final class RoutePanel: LocalDesktopWindow_RoutePanel {
  let owner: DesktopWindowModule
  let mount = NSView()
  let container = RouteContainer(frame: NSRect(x: 0, y: 0, width: 200, height: 48))
  var name: String?
  var panel: NSPanel?
  override var view: NSView { mount }

  init(owner: DesktopWindowModule, events: ExactNativeEvents) {
    self.owner = owner
    super.init(events: events)
  }

  override func update(_ props: Props) throws {
    let clear = props.chrome == "clear"
    guard props.chrome == nil || clear || props.chrome == "utility",
      props.level == nil || props.level == "floating" || props.level == "statusBar",
      !props.panelName.isEmpty, name == props.panelName || !owner.names.contains(props.panelName)
    else {
      throw NSError(
        domain: "route-panel", code: 1,
        userInfo: [
          NSLocalizedDescriptionKey:
            "Choose a unique panelName, utility or clear chrome and floating or statusBar level."
        ])
    }
    try owner.context.setRoute(props.route, in: container)
    if let name { owner.names.remove(name) }
    name = props.panelName
    owner.names.insert(props.panelName)
    let style: NSWindow.StyleMask =
      clear
      ? [.borderless, .nonactivatingPanel] : [.titled, .utilityWindow, .nonactivatingPanel]
    let window =
      panel
      ?? NSPanel(
        contentRect: container.bounds, styleMask: style, backing: .buffered, defer: false)
    if window.styleMask != style { window.styleMask = style }
    window.title = props.panelName
    window.isOpaque = !clear
    window.backgroundColor = clear ? .clear : .windowBackgroundColor
    window.hasShadow = !clear
    window.level = props.level == "statusBar" ? .statusBar : .floating
    window.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary]
    window.hidesOnDeactivate = false
    window.isMovableByWindowBackground = true
    if panel == nil {
      panel = window
      window.isReleasedWhenClosed = false
      window.contentView = container
      window.center()
    }
    if !window.isVisible { window.orderFrontRegardless() }
  }

  override func destroy() {
    panel?.orderOut(nil)
    panel?.contentView = nil
    panel = nil
    try? owner.context.setRoute(nil, in: container)
    if let name { owner.names.remove(name) }
    name = nil
  }
}
