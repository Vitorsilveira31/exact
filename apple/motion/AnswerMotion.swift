import UIKit

@MainActor func motionCommand(_ host: SessionView, _ kind: UInt32, _ id: UInt32) {
  let results = MotionResults.of(host)
  if kind == 112 {
    results.ticket = id
    return
  }
  let owner = host.snapshot?.header.session
  let generation = host.snapshot?.node(id)?.generation
  results.follow(id) { [weak host] ticket, finished in
    guard let host, host.session != nil else { return true }
    guard let scene = host.snapshot, let root = scene.order.first,
      let target = scene.nativeTarget(root)
    else { return false }
    guard scene.header.session == owner else { return true }
    let current = finished && scene.node(id)?.generation == generation
    return host.nativeInput(
      target, .revealend, request: UInt64(ticket), value: current ? "finished" : "cancelled",
      reportError: false)
  }
}
