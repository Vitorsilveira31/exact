import UIKit

/// The categories in the order of `textStyleBodies`, whose first body is of no category.
private let categories: [UIContentSizeCategory?] = [
  nil, .extraSmall, .small, .medium, .large, .extraLarge, .extraExtraLarge,
  .extraExtraExtraLarge, .accessibilityMedium, .accessibilityLarge, .accessibilityExtraLarge,
  .accessibilityExtraExtraLarge, .accessibilityExtraExtraExtraLarge,
]

func textSizeCategory(_ index: UInt32) -> UIContentSizeCategory? {
  categories.indices.contains(Int(index)) ? categories[Int(index)] : nil
}

/// UIKit orders an unspecified category below extra small but draws at the system size.
@MainActor
func textSizeTraits(_ traits: UITraitCollection, upTo limit: UIContentSizeCategory? = nil)
  -> UITraitCollection
{
  let original = traits.preferredContentSizeCategory
  var category = original
  if category == .unspecified {
    let system = UIScreen.main.traitCollection.preferredContentSizeCategory
    category = system == .unspecified ? .large : system
  }
  if let limit { category = min(category, limit) }
  guard category != original else { return traits }
  return UITraitCollection(traitsFrom: [
    traits, UITraitCollection(preferredContentSizeCategory: category),
  ])
}
