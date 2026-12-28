import ExactAppModules
import GameController

import struct ExactModules.CallContext

// Connects a full controller and a small one without an extended profile. The UI test names a
// button in a notification to press it.
final class PadModule: ExactModule {
  func connect(context _: CallContext, args: LocalPad_ConnectArgs) async throws -> String {
    await MainActor.run {
      // A simulator can start with its own MFi controller.
      for pad in GCController.controllers() {
        NotificationCenter.default.post(name: .GCControllerDidDisconnect, object: pad)
      }
      let made = [("full", GCController.withExtendedGamepad()), ("small", .withMicroGamepad())]
      for (kind, controller) in made {
        let profile = controller.physicalInputProfile
        for (name, button) in profile.buttons {
          hear("\(kind).\(name)") { button.setValue($0) }
        }
        if let shoulder = profile.buttons[GCInputRightShoulder] {
          hear("hold") { if $0 == 1 { shoulder.setValue(1) } }
          hear("release") { if $0 == 1 { shoulder.setValue(0) } }
        }
        let pad = profile.dpads[GCInputDirectionPad]
        hear("\(kind).Left") { pad?.setValueForXAxis(-$0, yAxis: 0) }
        hear("\(kind).Up") { pad?.setValueForXAxis(0, yAxis: $0) }
        hear("\(kind).Disconnect") { value in
          if value == 1 {
            NotificationCenter.default.post(name: .GCControllerDidDisconnect, object: controller)
          }
        }
        NotificationCenter.default.post(name: .GCControllerDidConnect, object: controller)
      }
      return args.name
    }
  }

  @MainActor private func hear(_ name: String, _ set: @escaping (Float) -> Void) {
    let press = Unmanaged.passRetained(Press(set)).toOpaque()
    CFNotificationCenterAddObserver(
      CFNotificationCenterGetDarwinNotifyCenter(), press,
      { _, press, _, _, _ in
        guard let press else { return }
        let set = Unmanaged<Press>.fromOpaque(press).takeUnretainedValue().set
        set(1)
        set(0)
      }, "org.exact.pads.\(name)" as CFString, nil, .deliverImmediately)
  }
}

private final class Press {
  let set: (Float) -> Void
  init(_ set: @escaping (Float) -> Void) { self.set = set }
}
