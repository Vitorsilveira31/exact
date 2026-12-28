@MainActor func applyButtonRole(_ button: SceneButton, _ face: ButtonFaceOverride?) {
  button.role = (face?.flags ?? 0) & 128 != 0 ? .destructive : .normal
}
