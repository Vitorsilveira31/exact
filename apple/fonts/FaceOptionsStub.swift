import CoreText

/// Without a face option a face's only feature is tabular figures.
@inline(__always) func fontFeatures(_: UInt32) -> [[CFString: Int]] {
  [
    [
      kCTFontFeatureTypeIdentifierKey: kNumberSpacingType,
      kCTFontFeatureSelectorIdentifierKey: kMonospacedNumbersSelector,
    ]
  ]
}

@inline(__always) func tightens(_: UInt32) -> Bool? { nil }
@inline(__always) func applyTightening<Label>(_: Label, _: UInt32) {}
@inline(__always) func copyTightening<Label>(_: Label, _: Label) {}
