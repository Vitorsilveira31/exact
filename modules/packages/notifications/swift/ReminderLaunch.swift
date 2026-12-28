import UIKit

extension AppDelegate {
  func application(
    _ application: UIApplication,
    willFinishLaunchingWithOptions options: [UIApplication.LaunchOptionsKey: Any]? = nil
  ) -> Bool {
    receiveReminderTaps(self)
    return true
  }
}
