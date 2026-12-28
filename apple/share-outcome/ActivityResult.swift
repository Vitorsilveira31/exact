import UIKit

extension SessionView {
  func observeShare(_ ticket: UInt64?, _ sheet: UIActivityViewController?) {
    guard let ticket else { return }
    let answer = ShareAnswer(self, ticket)
    guard let sheet else { return answer.finish("failed") }
    sheet.completionWithItemsHandler = { @Sendable _, completed, _, error in
      answer.finish(error != nil ? "failed" : completed ? "completed" : "cancelled")
    }
  }

  func postShareAnswer(_ ticket: UInt64, _ result: String) -> Bool {
    guard let scene = snapshot, let root = scene.order.first, let target = scene.nativeTarget(root)
    else { return false }
    return nativeInput(target, .shareend, request: ticket, value: result, reportError: false)
  }
}
