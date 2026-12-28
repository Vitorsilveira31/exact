import UIKit

extension SessionView {
  @MainActor func answerURL(_ text: String, _ id: UInt32, _ query: Bool, _ info: [String: Any]) {
    guard let target = snapshot?.nativeTarget(id), let owner = session else { return }
    // Even a synchronous refusal must wait until the command drain has returned.
    func report(_ result: String) {
      DispatchQueue.main.async { [weak self] in
        guard let self, session == owner,
          snapshot?.node(id)?.generation == target.target.generation
        else { return }
        nativeInput(target, .urlresult, value: result, reportError: false)
      }
    }
    let url = Self.allowedURL(text, in: info)
    if query {
      guard let url, let scheme = url.scheme?.lowercased(),
        let schemes = info["LSApplicationQueriesSchemes"] as? [String],
        schemes.contains(where: { $0.lowercased() == scheme })
      else { return report("unavailable") }
      report(UIApplication.shared.canOpenURL(url) ? "available" : "unavailable")
    } else if let url {
      UIApplication.shared.open(url) { report($0 ? "opened" : "failed") }
    } else {
      report("failed")
    }
  }
}
