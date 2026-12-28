func symbolValue(_ style: ExactSceneImageStyle?) -> UInt32 {
  (style?.palette_count ?? 0) >> 2
}

private func variableLevel(_ value: UInt32) -> Double {
  Double(Float(bitPattern: value - 1))
}

#if canImport(UIKit)
  import UIKit

  func variableSymbol(_ name: String, _ value: UInt32, _ config: UIImage.SymbolConfiguration?)
    -> UIImage?
  {
    guard value != 0 else { return nil }
    return UIImage(systemName: name, variableValue: variableLevel(value), configuration: config)
  }

  func variableButtonSymbol(_ name: String, _ style: ExactSceneImageStyle?) -> UIImage? {
    let value = symbolValue(style)
    guard value != 0 else { return nil }
    return symbolNamed(name) { variableSymbol($0, value, nil) }
  }
#else
  import AppKit

  func variableSymbol(_ name: String, _ value: UInt32, _ label: String?) -> NSImage? {
    guard value != 0 else { return nil }
    return NSImage(
      systemSymbolName: name, variableValue: variableLevel(value), accessibilityDescription: label)
  }
#endif
