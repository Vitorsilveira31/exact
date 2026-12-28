@MainActor func checkPadRelease() {
  let center = NotificationCenter.default
  let inactive = Notification.Name("Scene inactive")
  let scene = NSObject()
  var releases = 0
  let keys = PadKeys(inactive: inactive, belongs: { ($0 as? NSObject) === scene }) { _ in
    return { releases += 1 }
  }
  defer { withExtendedLifetime(keys) {} }
  let controller = GCController.withExtendedGamepad()
  center.post(name: .GCControllerDidConnect, object: controller)
  let button = controller.physicalInputProfile.buttons[GCInputRightShoulder]!
  func change(_ down: Bool) {
    button.pressedChangedHandler!(button, down ? 1 : 0, down)
    var drained = false
    DispatchQueue.main.async { drained = true }
    let deadline = Date().addingTimeInterval(5)
    while !drained && Date() < deadline { _ = RunLoop.main.run(mode: .default, before: deadline) }
    precondition(drained)
  }
  change(true)
  center.post(name: inactive, object: NSObject())
  precondition(releases == 0)
  center.post(name: inactive, object: scene)
  precondition(releases == 1)
  change(false)
  precondition(releases == 1)
  change(true)
  center.post(name: .GCControllerDidDisconnect, object: controller)
  precondition(releases == 2)
  change(false)
  precondition(releases == 2)
}

MainActor.assumeIsolated { checkPadRelease() }
