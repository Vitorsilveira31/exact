import Foundation

#if canImport(UIKit)
  import UIKit
#endif

/// The name of a symbol without the engine's `+fill`, which asks for the filled form.
func plainSymbol(_ name: String) -> String {
  name.hasSuffix("+fill") ? String(name.dropLast(5)) : name
}

/// Loads a symbol in its filled form if that was asked for and the system has one. `fill` stands
/// at the end of most names and before the badge of some, as in `folder.fill.badge.plus`.
func symbolNamed<Image>(_ name: String, _ load: (String) -> Image?) -> Image? {
  let plain = plainSymbol(name)
  if plain != name {
    if let badge = plain.range(of: ".badge.") {
      var filled = plain
      filled.insert(contentsOf: ".fill", at: badge.lowerBound)
      if let image = load(filled) { return image }
    }
    if let image = load(plain + ".fill") { return image }
  }
  return load(plain)
}

#if canImport(UIKit)
  /// The installed name that a symbol is drawn under, for an interface that takes a name.
  func symbolName(_ name: String) -> String {
    symbolNamed(name) { UIImage(systemName: $0) == nil ? nil : $0 } ?? plainSymbol(name)
  }
#endif
