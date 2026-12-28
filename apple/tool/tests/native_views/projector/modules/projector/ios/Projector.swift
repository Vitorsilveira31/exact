import ExactAppModules
import UIKit

final class ProjectorModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Projector.tag: Projector.factory { _, events in Projector(events: events) }]
  }
}

private final class Projector: LocalProjector_QuizProjector {
  let anchor = Anchor()
  override var view: UIView { anchor }
  override func update(_ props: Props) { anchor.feed.latest = props }
  override func destroy() { anchor.retire() }
}

@MainActor private final class Feed {
  private let displays = NSHashTable<Slide>.weakObjects()
  var latest: Projector.Props? {
    didSet {
      for display in displays.allObjects { display.render(latest) }
    }
  }

  func connect() -> Slide {
    let slide = Slide()
    displays.add(slide)
    slide.render(latest)
    return slide
  }

  func disconnect(_ slide: Slide) {
    displays.remove(slide)
    slide.render(nil)
  }
}

private final class Anchor: UIView {
  let feed = Feed()
  private weak var controller: UIViewController?
  private var registration: UISceneAccessoryRegistration?
  private var retired = false

  override func didMoveToWindow() {
    super.didMoveToWindow()
    unregister()
    guard !retired, window != nil else { return }
    var responder = next
    while let current = responder, !(current is UIViewController) { responder = current.next }
    guard let controller = responder as? UIViewController else { return }

    let config = UISceneConfiguration(name: nil, sessionRole: .windowExternalDisplayNonInteractive)
    config.delegateClass = ProjectorScene.self
    registration = controller.registerSceneAccessory(
      .externalNonInteractive(sceneConfiguration: config, userInfo: feed))
    self.controller = controller
  }

  private func unregister() {
    if let registration { controller?.unregisterSceneAccessory(registration) }
    registration = nil
    controller = nil
  }

  func retire() {
    retired = true
    feed.latest = nil
    unregister()
  }
}

private final class ProjectorScene: UIResponder, UIWindowSceneDelegate {
  var window: UIWindow?
  private var feed: Feed?

  func scene(
    _ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions
  ) {
    guard session.role == .windowExternalDisplayNonInteractive,
      let scene = scene as? UIWindowScene, let feed = options.sceneAccessoryUserInfo as? Feed
    else { return }
    self.feed = feed
    let window = UIWindow(windowScene: scene)
    window.rootViewController = feed.connect()
    window.isUserInteractionEnabled = false
    self.window = window
    window.isHidden = false
  }

  func sceneDidDisconnect(_ scene: UIScene) {
    if let slide = window?.rootViewController as? Slide { feed?.disconnect(slide) }
    window = nil
    feed = nil
  }
}

private final class Slide: UIViewController {
  private let question = UILabel()
  private let answer = UILabel()

  override func loadView() {
    let root = UIView()
    root.backgroundColor = .black
    root.isUserInteractionEnabled = false
    let stack = UIStackView(arrangedSubviews: [question, answer])
    stack.axis = .vertical
    stack.spacing = 32
    stack.translatesAutoresizingMaskIntoConstraints = false
    root.addSubview(stack)
    let guide = root.safeAreaLayoutGuide
    NSLayoutConstraint.activate([
      stack.centerYAnchor.constraint(equalTo: guide.centerYAnchor),
      stack.leadingAnchor.constraint(equalTo: guide.leadingAnchor, constant: 32),
      stack.trailingAnchor.constraint(equalTo: guide.trailingAnchor, constant: -32),
      stack.topAnchor.constraint(greaterThanOrEqualTo: guide.topAnchor),
    ])
    for label in [question, answer] {
      label.numberOfLines = 0
      label.textAlignment = .center
      label.textColor = .white
      label.font = .systemFont(ofSize: 56, weight: .semibold)
    }
    view = root
  }

  func render(_ props: Projector.Props?) {
    question.text = props?.question
    answer.text = props?.answer
    answer.isHidden = answer.text?.isEmpty != false
  }
}
