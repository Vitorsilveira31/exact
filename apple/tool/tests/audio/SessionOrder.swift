import Foundation

/// Stop the first caller after it has chosen a category. Release it when the
/// second tries to take the same monitor or completes without taking it.
@main final class SessionOrder: Sendable {
  let chapterFirst: Bool
  let checked = DispatchSemaphore(value: 0)
  let attempted = DispatchSemaphore(value: 0)
  let finished = DispatchSemaphore(value: 0)

  init(chapterFirst: Bool) { self.chapterFirst = chapterFirst }

  func objc_sync_enter(_ session: AVAudioSession) {
    if Thread.isMainThread != chapterFirst { attempted.signal() }
    ObjectiveC.objc_sync_enter(session)
  }

  func beforeWrite(_ chapter: Bool) {
    if chapter == chapterFirst {
      checked.signal()
      precondition(attempted.wait(timeout: .now() + 10) == .success)
    }
  }

  func play(_ chapter: Bool) {
    if chapter != chapterFirst {
      precondition(checked.wait(timeout: .now() + 10) == .success)
    }
    try! activateSoundSession(longForm: chapter)
    if chapter != chapterFirst { attempted.signal() }
  }

  @MainActor static func main() throws {
    let session = AVAudioSession.sharedInstance()
    for first in [true, false] {
      try session.setCategory(.soloAmbient)
      let order = SessionOrder(chapterFirst: first)
      DispatchQueue.global().async {
        order.play(false)
        order.finished.signal()
      }
      order.play(true)
      precondition(order.finished.wait(timeout: .now() + 10) == .success)
      precondition(
        session.category == .playback && session.routeSharingPolicy == .longFormAudio,
        "Lost the chapter route with chapterFirst=\(first)")
    }
    print("both orders passed")
  }
}
