import ExactAppModules
import Foundation

final class FitCaptionModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Caption.tag: Caption.factory { _, events in Caption(events: events) }]
  }
}

private final class Caption: LocalFitCaption_FitCaption {
  private let label = CaptionLabel()
  override var view: ExactNativeView { label }

  override func update(_ props: Props) {
    label.report = { [weak self] size in self?.events.intrinsicSize(size) }
    label.choices = props.choices.map { $0.components(separatedBy: "\n") }
    label.fit()
  }

  override func destroy() {
    label.report = nil
  }
}

extension CaptionLabel {
  func fit() {
    let width = bounds.width
    guard let report else { return }
    let attributes: [NSAttributedString.Key: Any] = [.font: bodyFont]
    let selected = choices.first { lines in
      lines.allSatisfy { ($0 as NSString).size(withAttributes: attributes).width <= width }
    }
    let lines = selected ?? choices.last ?? []
    display(lines)
    let height = lineHeight * CGFloat(choices.map(\.count).max() ?? 1)
    // Reserve height before the first layout. The column overrides the initial minimum.
    let size = CGSize(width: width > 0 ? width : 1, height: height)
    if size != reported {
      reported = size
      report(size)
    }
  }
}
