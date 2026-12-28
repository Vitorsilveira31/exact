import CoreText

#if canImport(UIKit)
  import UIKit
#endif

/// The font features of a face's `numeric` value: tabular figures in bit 0 and `font-variant-caps`
/// in the two bits above it. The capitals are the font's own. A font without them draws its
/// ordinary letters.
func fontFeatures(_ numeric: UInt32) -> [[CFString: Int]] {
  var features: [[CFString: Int]] = []
  func add(_ type: Int, _ selector: Int) {
    features.append([
      kCTFontFeatureTypeIdentifierKey: type, kCTFontFeatureSelectorIdentifierKey: selector,
    ])
  }
  if numeric & 1 != 0 { add(kNumberSpacingType, kMonospacedNumbersSelector) }
  if numeric & 6 != 0 { add(kLowerCaseType, kLowerCaseSmallCapsSelector) }
  if numeric & 4 != 0 { add(kUpperCaseType, kUpperCaseSmallCapsSelector) }
  return features
}

/// Whether a line may draw its letters closer before it is cut, or nil for the platform's own rule.
func tightens(_ numeric: UInt32) -> Bool? {
  (numeric >> 4) & 3 == 0 ? nil : (numeric >> 4) & 3 == 2
}

#if canImport(UIKit)
  @MainActor func applyTightening(_ label: UILabel, _ numeric: UInt32) {
    label.allowsDefaultTighteningForTruncation = tightens(numeric) ?? false
  }

  @MainActor func copyTightening(_ source: UILabel, _ target: UILabel) {
    target.allowsDefaultTighteningForTruncation = source.allowsDefaultTighteningForTruncation
  }
#endif
