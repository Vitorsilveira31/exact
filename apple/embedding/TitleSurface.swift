import SwiftUI

/// A session whose entire content is a single unpadded, wrapping title.
@MainActor public final class ExactTitleSurface: ObservableObject {
  fileprivate let session: UIView
  private var sizing: UILabel?
  private var snapshot: Title?
  @Published fileprivate var revision = 0

  private struct Title: Equatable {
    var text: NSAttributedString?
    let font: UIFont
    let lines: Int
    let mode: NSLineBreakMode
    let strategy: NSParagraphStyle.LineBreakStrategy
    let alignment: NSTextAlignment
    let tightening: Bool
    let shrinks: Bool
    let minimumScale: CGFloat
    let scale: CGFloat
    #if TYPOGRAPHY
      let wrapHints: Bool?
    #endif

    @MainActor init(_ label: UILabel) {
      text = label.text?.isEmpty == false ? label.attributedText : nil
      font = label.font
      lines = label.numberOfLines
      mode = label.lineBreakMode
      strategy = label.lineBreakStrategy
      alignment = label.textAlignment
      tightening = label.allowsDefaultTighteningForTruncation
      shrinks = label.adjustsFontSizeToFitWidth
      minimumScale = label.minimumScaleFactor
      scale = max(1, label.traitCollection.displayScale)
      #if TYPOGRAPHY
        wrapHints = (label as? TypographyLabel)?.wrapHints
      #endif
    }

    @MainActor func makeLabel() -> UILabel {
      let label: UILabel
      #if TYPOGRAPHY
        if let wrapHints {
          let styled = TypographyLabel()
          styled.wrapHints = wrapHints
          label = styled
        } else {
          label = UILabel()
        }
      #else
        label = UILabel()
      #endif
      label.font = font
      label.numberOfLines = lines
      label.lineBreakMode = mode
      label.lineBreakStrategy = strategy
      label.textAlignment = alignment
      label.allowsDefaultTighteningForTruncation = tightening
      label.adjustsFontSizeToFitWidth = shrinks
      label.minimumScaleFactor = minimumScale
      label.attributedText = text
      return label
    }
  }

  public init(session: UIView) {
    self.session = session
  }

  /// Publish the resolved label after applying a scene, including font changes.
  /// Pass nil when the scene removes the title.
  public func publish(_ label: UILabel?) {
    var next = label.map(Title.init)
    guard next != snapshot else { return }
    if let text = next?.text { next?.text = text.copy() as? NSAttributedString }
    sizing = next?.makeLabel()
    snapshot = next
    revision &+= 1
  }

  /// Nil asks for the ideal size. Zero asks for the narrowest wrapping width.
  public func measure(width: CGFloat?) -> CGSize? {
    guard let sizing, let snapshot else { return nil }
    var text = snapshot.text
    #if TYPOGRAPHY
      if width == 0, let styled = sizing as? TypographyLabel, let source = text {
        text = styled.layoutText(source) { _ in }
      }
    #endif
    return fitTitle(
      width: width, scale: snapshot.scale, text: text,
      characters: snapshot.mode == .byCharWrapping, fit: sizing.sizeThatFits)
  }
}

/// SwiftUI places the session through its normal UIView layout pass.
@available(iOS 16, *)
public struct ExactTitleView: View {
  private let surface: ExactTitleSurface

  public init(surface: ExactTitleSurface) {
    self.surface = surface
  }

  public var body: some View {
    TitlePlacement(surface: surface).id(ObjectIdentifier(surface))
  }
}

@available(iOS 16, *)
private struct TitlePlacement: UIViewRepresentable {
  @ObservedObject var surface: ExactTitleSurface

  func makeUIView(context: Context) -> UIView { surface.session }

  func updateUIView(_ uiView: UIView, context: Context) { _ = surface.revision }

  func sizeThatFits(_ proposal: ProposedViewSize, uiView: UIView, context: Context) -> CGSize? {
    surface.measure(width: proposal.width == .infinity ? nil : proposal.width)
  }
}
