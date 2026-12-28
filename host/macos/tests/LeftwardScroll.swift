import AppKit

// Content that continues to the left starts at the right end of AppKit's clip and keeps its
// distance from there.
MainActor.assumeIsolated {
  let window = NSWindow(
    contentRect: NSMakeRect(0, 0, 400, 300), styleMask: [.titled], backing: .buffered, defer: false)
  let pane = window.contentView!
  let host = SessionView()
  host.snapshot!.leftward = 3
  let rail = SceneScrollView(nodeId: 3, frame: CGRect(x: 0, y: 0, width: 300, height: 80))
  rail.host = host
  host.views[3] = rail
  pane.addSubview(rail)
  func expect(_ x: CGFloat, _ line: UInt = #line) {
    let shown = rail.contentView.bounds.minX
    precondition(shown == x, "\(shown), expected \(x)", line: line)
  }
  func resize(_ width: CGFloat) {
    let size = CGSize(width: width, height: 80)
    rail.updateExtent(rail.flippedDoc.frame.size, paneSize: size) { rail.setFrameSize(size) }
  }
  rail.updateExtent(CGSize(width: 1200, height: 80))
  expect(900)
  rail.updateExtent(CGSize(width: 1800, height: 80))
  expect(1500)
  // 200 points from the start, through more content and both ways of a resize.
  rail.moveClip(to: CGPoint(x: 1300, y: 0))
  rail.updateExtent(CGSize(width: 2000, height: 80))
  expect(1500)
  resize(350)
  expect(1450)
  resize(300)
  expect(1500)
  // The far end stays in reach.
  rail.moveClip(to: .zero)
  expect(0)
  // A direction that changes while the app runs keeps the distance from the start.
  rail.moveClip(to: CGPoint(x: 1600, y: 0))
  host.snapshot!.leftward = nil
  rail.updateExtent(CGSize(width: 2000, height: 80))
  expect(100)
  host.snapshot!.leftward = 3
  rail.updateExtent(CGSize(width: 2000, height: 80))
  expect(1600)
  // Another node can take the view over.
  rail.resetForRecycle(oldId: 3, newId: 4, host: host)
  rail.updateExtent(CGSize(width: 1200, height: 80))
  expect(0)
}
