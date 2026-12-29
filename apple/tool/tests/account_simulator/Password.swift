import UIKit

func exact_apple_auth_sheet_scheme(
  _ callback: UnsafePointer<UInt8>?, _ length: Int, _ url: UnsafePointer<UInt8>?,
  _ count: Int, _ out: UnsafeMutablePointer<UInt8>?, _ capacity: Int
) -> Int {
  fatalError("Password sign-in asked for a browser callback")
}

final class SessionView: UIView {}
enum AccountOriginHost {
  typealias SheetDone = (Int32, String?) -> Void
}

@main final class Probe: UIResponder, UIApplicationDelegate {
  var window: UIWindow?
  let route = UIViewController()
  let view = SessionView()
  let button = UIButton(type: .system)
  var answers = 0

  func application(
    _ application: UIApplication,
    didFinishLaunchingWithOptions options: [UIApplication.LaunchOptionsKey: Any]?
  ) -> Bool {
    let window = UIWindow(frame: UIScreen.main.bounds)
    self.window = window
    let root = UIViewController()
    window.rootViewController = root
    window.makeKeyAndVisible()
    route.view.addSubview(view)
    button.frame = CGRect(x: 20, y: 100, width: 240, height: 60)
    button.setTitle("Open", for: .normal)
    button.addAction(UIAction { _ in self.open() }, for: .touchUpInside)
    route.view.addSubview(button)
    DispatchQueue.main.async { root.present(self.route, animated: false) }
    return true
  }

  func open() {
    precondition(route.presentedViewController == nil)
    let step = answers
    var fields: [UITextField] = []
    accountOriginAuthorize(view, "https://login.example:8443/token", "") { end, value in
      precondition(self.answers == step && fields.count == 2)
      precondition(fields.allSatisfy { ($0.text ?? "").isEmpty })
      if step == 0 {
        precondition(end == 0 && value == "person\0sample")
      } else {
        precondition(end == 1 && value == nil)
      }
      self.answers += 1
      self.button.setTitle(["Submitted", "Cancelled", "Detached"][step], for: .normal)
    }
    let alert = route.presentedViewController as! UIAlertController
    precondition(alert.title == "Sign in to login.example:8443")
    fields = alert.textFields!
    precondition(fields[1].isSecureTextEntry)
    let submit = alert.actions.first { $0.title == "Sign in" }!
    precondition(!submit.isEnabled)
    fields[0].text = "person"
    fields[0].sendActions(for: .editingChanged)
    precondition(!submit.isEnabled)
    fields[1].text = "sample"
    fields[1].sendActions(for: .editingChanged)
    precondition(submit.isEnabled)
    if step == 2 {
      precondition(alert.isBeingPresented)
      closeAuthHost(view)
    }
  }
}
