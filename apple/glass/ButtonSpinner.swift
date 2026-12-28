import UIKit

/// The spinner stands in the place of an image, so the button's face keeps the image's rules.
func buttonSpinnerImage(_ source: String) -> (
  image: UIImage, tint: UIColor?, painted: Bool
)? {
  spinnerWords(source).map { _ in (UIImage(), nil, true) }
}

/// https://developer.apple.com/documentation/uikit/uibutton/configuration-swift.struct/showsactivityindicator
@MainActor func showButtonSpinner(
  _ view: SessionView, _ config: inout UIButton.Configuration, _ button: SceneButton
) {
  let words = buttonSymbolIdentityHook(view, button).flatMap { spinnerWords($0.2) }
  button.accessibilityValue =
    words.flatMap(spokenProgress) ?? authoredValue(view, UInt32(button.tag))
  guard words != nil else { return }
  config.image = nil
  config.showsActivityIndicator = true
}

@MainActor @inline(__always) private func authoredValue<T: UIView>(_: T, _: UInt32) -> String? {
  nil
}
// An app without images links no symbols in its buttons.
@MainActor @inline(__always) private func buttonSymbolIdentityHook<T: UIView>(
  _: T, _: SceneButton
) -> (UInt32, UInt32, String)? { nil }

/// A bar button item has no spinner of its own, so it shows a button that has one.
private final class BarSpinner: UIButton {
  weak var item: UIBarButtonItem?

  // UIKit reads these from the view, and the item can change them later.
  override var accessibilityIdentifier: String? {
    get { item?.accessibilityIdentifier }
    set {}
  }
  override var accessibilityLabel: String? {
    get { item?.accessibilityLabel }
    set {}
  }
}

@MainActor func barSpinner(_ symbol: String) -> UIButton? {
  guard let words = spinnerWords(symbol) else { return nil }
  var config = UIButton.Configuration.plain()
  config.showsActivityIndicator = true
  let button = BarSpinner(configuration: config)
  button.accessibilityValue = spokenProgress(words)
  return button
}

@MainActor func isBarSpinner(_ item: UIBarButtonItem) -> Bool { item.customView is BarSpinner }

/// Moves what the item does, says and looks like to its spinner.
@MainActor func showBarSpinner(_ button: UIButton, in item: UIBarButtonItem) {
  (button as? BarSpinner)?.item = item
  if let action = item.primaryAction {
    button.addAction(action, for: .primaryActionTriggered)
  }
  button.configuration?.activityIndicatorColorTransformer = .init { [weak item] own in
    // UIKit gives a custom view the tint of the window, and its own items the ink of the glass.
    if #available(iOS 26, *) {
      return item?.style == .prominent ? .white : item?.tintColor ?? .label
    }
    return item?.tintColor ?? own
  }
  button.menu = item.menu
  button.showsMenuAsPrimaryAction = item.primaryAction == nil
  button.isEnabled = item.isEnabled
  item.customView = button
}

/// UIKit's own words, "In progress", where the app gives none.
@MainActor private func spokenProgress(_ words: String) -> String? {
  guard words.isEmpty else { return words }
  // One that stands still says "Progress halted".
  let spinner = UIActivityIndicatorView()
  spinner.startAnimating()
  return spinner.accessibilityLabel
}
