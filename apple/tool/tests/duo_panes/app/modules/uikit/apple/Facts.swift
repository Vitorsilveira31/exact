import ExactAppModules
import GameController
import UIKit

final class UikitModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Facts.tag: Facts.factory { _, events in Facts(events: events) }]
  }
}

/// Tells what UIKit itself says about the page that holds this view, in window coordinates.
final class Facts: LocalUikit_UikitFacts {
  private let anchor = ExactNativeView()
  private var firstPanes: [ObjectIdentifier]?
  private lazy var controller: GCController = {
    let pad = GCController.withExtendedGamepad()
    NotificationCenter.default.post(name: .GCControllerDidConnect, object: pad)
    return pad
  }()
  override var view: ExactNativeView { anchor }

  override func perform(_ command: Command) throws {
    if case .mirror = command {
      if #available(iOS 17.0, *) {
        anchor.window?.traitOverrides.layoutDirection = .rightToLeft
      }
      return
    }
    if case .pad = command {
      let pad = controller.extendedGamepad!
      for button in [pad.buttonA, pad.buttonB] {
        button.setValue(1)
        button.setValue(0)
      }
      return
    }
    guard #available(iOS 27.2, *) else { throw CancellationError() }
    var next: UIResponder? = anchor
    while let current = next, !(current is UIViewController) { next = current.next }
    guard let page = (next as? UIViewController)?.view else { throw CancellationError() }
    let edge: NSDirectionalRectEdge =
      switch page.traitCollection.verticalBarEdge {
      case .leading: .leading
      case .trailing: .trailing
      default: .bottom
      }
    let bar = page.layoutGuide(for: .bar(onEdge: edge))
    page.layoutIfNeeded()
    let frames = [
      ("page", page.bounds), ("safe", page.safeAreaLayoutGuide.layoutFrame),
      ("bar", bar.layoutFrame), ("margins", page.layoutMarginsGuide.layoutFrame),
    ]
    let told = frames.map { "\($0) \(Self.words(page.convert($1, to: nil)))" }
    try emitTold("\(told.joined(separator: "; ")); \(arrangement(page))")
  }

  @available(iOS 27.2, *)
  private func arrangement(_ page: UIView) -> String {
    var next: UIResponder? = page
    while let current = next, !(current is UIViewController) { next = current.next }
    let children = (next as? UIViewController)?.children ?? []
    guard let pair = children.lazy.compactMap({ $0 as? UIArrangementViewController }).first else {
      return "none"
    }
    let placements: [UIArrangementViewController.ViewPlacement] = [.primary, .secondary]
    let panes =
      [ObjectIdentifier(pair)]
      + placements.compactMap {
        pair.viewController(for: $0).map(ObjectIdentifier.init)
      }
    if firstPanes == nil { firstPanes = panes }
    let retained = panes.count == 3 && panes == firstPanes
    return "retained \(retained); "
      + placements.map { placement in
        guard let state = pair.state(for: placement) else { return "none" }
        let frame = pair.viewController(for: placement)?.viewIfLoaded.map {
          Self.words($0.convert($0.bounds, to: nil))
        }
        let hidden = state.isHidden ? " hidden" : ""
        return "z\(state.zIndex) axis\(state.splitAxis.rawValue)\(hidden) \(frame ?? "")"
      }.joined(separator: " | ")
  }

  private static func words(_ r: CGRect) -> String {
    [r.minX, r.minY, r.width, r.height].map { String(Int($0.rounded())) }.joined(separator: " ")
  }
}
