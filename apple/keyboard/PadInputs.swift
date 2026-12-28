import GameController

private enum PadInputs {
  /// What `aria-keyshortcuts` calls the buttons.
  static let names = [
    "GamepadA", "GamepadB", "GamepadX", "GamepadY", "GamepadLeftShoulder", "GamepadRightShoulder",
    "GamepadLeftTrigger", "GamepadRightTrigger", "GamepadView", "GamepadMenu",
    "GamepadLeftThumbstick", "GamepadRightThumbstick", "GamepadDPadUp", "GamepadDPadDown",
    "GamepadDPadLeft", "GamepadDPadRight",
  ]

  static func buttons(_ controller: GCController) -> [(String, GCControllerButtonInput)] {
    let buttons = controller.physicalInputProfile.buttons
    let pad = controller.physicalInputProfile.dpads[GCInputDirectionPad]
    let inputs = [
      buttons[GCInputButtonA], buttons[GCInputButtonB], buttons[GCInputButtonX],
      buttons[GCInputButtonY], buttons[GCInputLeftShoulder], buttons[GCInputRightShoulder],
      buttons[GCInputLeftTrigger], buttons[GCInputRightTrigger], buttons[GCInputButtonOptions],
      buttons[GCInputButtonMenu], buttons[GCInputLeftThumbstickButton],
      buttons[GCInputRightThumbstickButton], pad?.up, pad?.down, pad?.left, pad?.right,
    ]
    return zip(names, inputs).compactMap { name, input in input.map { (name, $0) } }
  }
}
