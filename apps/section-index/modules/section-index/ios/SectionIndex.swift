import ExactAppModules
import UIKit

final class SectionIndexModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [SectionIndex.tag: SectionIndex.factory { _, events in SectionIndex(events: events) }]
  }
}

private final class SectionIndex: LocalSectionIndex_SectionIndex {
  private let control = IndexControl()
  override var view: UIView { control }

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    control.jump = { [weak self] key in try? self?.emitJump(key) }
  }

  override func update(_ props: Props) {
    control.setEntries(props.entries.map { .init(label: $0.label, key: $0.key) })
  }

  override func destroy() {
    control.jump = nil
  }
}
