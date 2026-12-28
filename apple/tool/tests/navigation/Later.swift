import Foundation

struct Revision { var entries = [1] }

final class CADisplayLink: NSObject {
  var stopped = false
  init(target: Any, selector: Selector) {}
  func add(to: RunLoop, forMode: RunLoop.Mode) {}
  func invalidate() { stopped = true }
}

final class SessionView {
  struct Snapshot {
    struct Header { var revision: UInt64 = 1 }
    var header = Header()
  }
  var snapshot: Snapshot? = Snapshot()
  var acknowledgement: Bool?
  var takes = 0

  // After each part the engine leaves one take empty until the next frame.
  func take() {
    takes += 1
    if takes == 2 || takes == 4 {
      snapshot?.header.revision += 1
      acknowledgement = true
    }
  }
}

@main
struct Check {
  @MainActor static func main() {
    let view = SessionView()
    let rows = LaterRows(view)
    let link = CADisplayLink(target: rows, selector: #selector(LaterRows.frame))
    rows.frame(link)
    // The acknowledgement callback takes a part between display ticks.
    view.take()
    view.acknowledgement = nil
    for _ in 0..<6 where !link.stopped {
      rows.frame(link)
      view.acknowledgement = nil
    }
    precondition(view.takes == 6 && link.stopped, "lost a batch or kept ticking after the end")
  }
}
