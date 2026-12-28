@_exported import CoreGraphics
@_exported import Foundation

// The part of UIKit that the hinge reader uses. The check turns the hinge and moves the scene.
@MainActor open class UIScene: NSObject {
  public enum ActivationState: Sendable {
    case unattached, foregroundActive, foregroundInactive, background
  }
  public static let didEnterBackgroundNotification = Notification.Name("background")
  public static let willEnterForegroundNotification = Notification.Name("foreground")
  public var activationState = ActivationState.foregroundActive
}

@MainActor public final class UIWindowScene: UIScene {}

@MainActor public final class UIWindow {
  public init() {}
  public var windowScene: UIWindowScene? = UIWindowScene()
}

@MainActor open class UIView: NSObject {
  public var window: UIWindow? {
    didSet {
      didMoveToWindow()
      for view in subviews { view.window = window }
    }
  }
  public private(set) var interactions: [UIHingeInteraction] = []
  public private(set) var subviews: [UIView] = []
  private weak var superview: UIView?
  public init(frame: CGRect = .zero) { super.init() }
  public required init?(coder: NSCoder) { nil }
  open func didMoveToWindow() {}
  public func addSubview(_ view: UIView) {
    subviews.append(view)
    view.superview = self
    view.window = window
  }
  public func removeFromSuperview() {
    superview?.subviews.removeAll { $0 === self }
    superview = nil
    window = nil
  }
  public func addInteraction(_ interaction: UIHingeInteraction) {
    interaction.view = self
    interactions.append(interaction)
  }
  public func removeInteraction(_ interaction: UIHingeInteraction) {
    interaction.view = nil
    interactions.removeAll { $0 === interaction }
  }
}

public struct UIHinge {
  public enum Status { case unknown, closed, partiallyOpen, fullyOpen }
  public var status: Status
  public var angle: CGFloat
  public init(_ status: Status, _ angle: CGFloat) { (self.status, self.angle) = (status, angle) }
}

@MainActor public final class UIHingeInteraction {
  public struct Update { public var hinge: UIHinge? }
  public fileprivate(set) weak var view: UIView?
  public var isEnabled = true {
    didSet {
      if !isEnabled && hadHinge { turn(nil) }
    }
  }
  private var hadHinge = false
  private let handler: (UIHingeInteraction, Update) -> Void
  public init(_ handler: @escaping (UIHingeInteraction, Update) -> Void) { self.handler = handler }
  public func turn(_ hinge: UIHinge?) {
    hadHinge = hinge != nil
    handler(self, Update(hinge: hinge))
  }
}
