import ExactModules
import Foundation

@main struct Replies {
  @MainActor static func main() async {
    var host: WatchModules? = WatchModules()
    let operations = ["readID", "save", "readings", "readings", "numbers", "unknown"]
    for (index, name) in operations.enumerated() {
      let id = UInt64(index + 1)
      let context = CallContext(
        sessionId: 1, generation: 1, owner: 1, requestId: id, origin: .app,
        userActivation: false, foreground: true)
      let request = WatchRequest.start(context, "local/probe.\(name)", Data("{}".utf8))
      var replies = [String]()
      host!.run([request]) { reply in
        switch reply {
        case .sample(let ticket, let data):
          precondition(ticket == id)
          replies.append(String(decoding: data, as: UTF8.self))
          await Task.yield()
          return false
        case .finish(let ticket, let ok, let data):
          precondition(ticket == id && !ok)
          replies.append(String(decoding: data, as: UTF8.self))
          return true
        }
      }
      await host!.tasks[id]!.value
      let subject = id == 1 ? "The module result" : "Field id"
      let refusal =
        "unsafeInteger\0\(subject) contains an integer outside the JavaScript safe integer range. Return a decimal string instead."
      let expected = [refusal, refusal, refusal, #"{"id":93}"#, "1", ""]
      precondition(replies == [expected[index]], "\(name) returned \(replies)")
    }
    host = nil
    print("closed")
  }
}
