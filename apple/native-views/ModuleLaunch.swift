import UIKit

extension AppDelegate {
  /// UIKit calls this before a scene connects, also when iOS starts the app in the background.
  func application(
    _ application: UIApplication,
    willFinishLaunchingWithOptions options: [UIApplication.LaunchOptionsKey: Any]? = nil
  ) -> Bool {
    receiveReminderTaps(self)
    launchAppModules(AppModuleHost.owned(by: self))
    return true
  }
}

@MainActor private func receiveReminderTaps(_: some UIResponder) {}

/// The first window takes the modules made at launch, so that its calls reach what they rejoined.
@MainActor func adoptLaunchedModules(_: UIViewController, _ view: SessionView) {
  guard let app = UIApplication.shared.delegate else { return }
  AppModuleHost.move(from: app, to: view)
}
