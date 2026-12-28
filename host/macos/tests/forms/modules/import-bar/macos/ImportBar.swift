import AppKit
import ExactAppModules

final class ImportBarModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [ImportBar.tag: ImportBar.factory { _, events in ImportBar(events: events) }]
  }
}

class ImportIndicator: NSProgressIndicator {
  override func accessibilityValue() -> NSNumber? {
    isIndeterminate ? nil : NSNumber(value: doubleValue)
  }
  override func accessibilityMinValue() -> Any? { isIndeterminate ? nil : minValue }
  override func accessibilityMaxValue() -> Any? { isIndeterminate ? nil : maxValue }
}

final class ImportBar: LocalImportBar_ImportBar {
  private let indicator: ImportIndicator
  override var view: NSView { indicator }

  init(events: ExactNativeEvents, indicator: ImportIndicator = ImportIndicator()) {
    self.indicator = indicator
    super.init(events: events)
    indicator.style = .bar
    indicator.maxValue = 1
  }

  override func update(_ props: Props) {
    indicator.setAccessibilityLabel(props.label)
    if props.known {
      indicator.stopAnimation(nil)
      indicator.isIndeterminate = false
      indicator.doubleValue = props.fraction.isFinite ? min(1, max(0, props.fraction)) : 0
    } else {
      indicator.isIndeterminate = true
      indicator.startAnimation(nil)
    }
  }

  override func destroy() {
    indicator.stopAnimation(nil)
  }
}
