import Foundation

final class SessionView {}
enum AppWindowUpdates {
  typealias Update = (kind: UInt32, arg: UInt32)
}

func restartWindow(_: SessionView, _ commands: [(UInt32, UInt32)]) -> Bool {
  restartRoute(commands[...]) == "/🍎"
}

@main struct Check {
  @MainActor static func main() async throws {
    let screen = ScreenController()
    prepareAppTransport(screen)
    precondition(screen.launchTransports.count == 2)
    screen.launchTransports.removeAll()
    prepareAppTransport(screen, restartingAt: "/login")
    precondition(screen.launchTransports.count == 1)

    let host = SessionView()
    precondition(restartWorkerWindow(host, [(9, 0), (114, 2), (115, 47), (115, 127822), (9, 0)]))
    precondition(!restartWorkerWindow(host, [(114, 2), (115, 47)]))
    precondition(restartRoute([(114, 1), (115, 0xD800)]) == nil)
    precondition(restartRoute([(114, 1), (9, 47)]) == nil)

    let file = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    defer { try? FileManager.default.removeItem(at: file) }
    let queue = DispatchQueue(label: "words")
    func clear(_ url: URL) async -> Bool {
      await withCheckedContinuation { done in
        afterClearingAnswers((queue, url)) { done.resume(returning: $0) }
      }
    }
    queue.async { try! Data("A".utf8).write(to: file) }
    for _ in 0..<2 {
      let cleared = await clear(file)
      precondition(cleared && !FileManager.default.fileExists(atPath: file.path))
    }
    try Data().write(to: file)
    let cleared = await clear(file.appendingPathComponent("invalid"))
    precondition(!cleared)
  }
}

enum CommandLine { static let arguments = ["--two"] }
class ScreenController {
  var launchTransports = [TransportOwner]()
  let isPrimaryScene = true
  func shouldAttachTransport() -> Bool { true }
}
class TransportOwner {}
class TransportAppDelegate { func takeEarlyTransport() -> TransportOwner? { nil } }
enum UIApplication { static let shared = UIApplicationStub() }
class UIApplicationStub { var delegate: AnyObject? }
