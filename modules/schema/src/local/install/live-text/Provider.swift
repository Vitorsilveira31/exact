import ExactAppModules
import ImageIO
import VisionKit

#if os(macOS)
  import AppKit
  private typealias Selection = ImageAnalysisOverlayView
  private typealias SelectionDelegate = ImageAnalysisOverlayViewDelegate
#else
  import UIKit
  private typealias Selection = ImageAnalysisInteraction
  private typealias SelectionDelegate = ImageAnalysisInteractionDelegate
#endif

final class LiveTextModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Page.tag: Page.factory { _, events in Page(events: events) }]
  }
}

private final class Page: LocalLiveText_LiveText {
  private let page = PageView()
  override var view: ExactNativeView { page }

  override func update(_ props: Props) {
    page.show(props.src)
  }

  override func destroy() {
    page.show("")
  }
}

private func readPage(_ name: String) async -> CGImage? {
  #if os(macOS)
    let files = ExactAppFiles(
      home: NSHomeDirectory(), mac: (Bundle.main.bundleIdentifier ?? "", NSTemporaryDirectory()))
  #else
    let files = ExactAppFiles(home: NSHomeDirectory(), mac: nil)
  #endif
  guard !Task.isCancelled,
    let read = try? files.imageBytes(name, limit: 32 * 1024 * 1024), read.file != nil,
    !Task.isCancelled, let source = CGImageSourceCreateWithData(read.data as CFData, nil)
  else { return nil }
  return CGImageSourceCreateThumbnailAtIndex(
    source, 0,
    [
      kCGImageSourceCreateThumbnailFromImageAlways: true,
      kCGImageSourceCreateThumbnailWithTransform: true,
      kCGImageSourceThumbnailMaxPixelSize: 4096,
      kCGImageSourceShouldCacheImmediately: true,
    ] as CFDictionary)
}

private final class PageView: ExactNativeView, SelectionDelegate {
  let selection = Selection()
  private lazy var analyzer = ImageAnalyzer()
  private var source = ""
  private var generation = 0
  private(set) var work: Task<Void, Never>?
  private var pixels = CGSize.zero

  #if os(macOS)
    let picture = NSImageView()
    override func layout() {
      super.layout()
      fit()
    }

    func contentView(for overlayView: Selection) -> NSView? { picture }
  #else
    let picture = UIImageView()
    override func layoutSubviews() {
      super.layoutSubviews()
      fit()
    }
  #endif

  override init(frame: CGRect) {
    super.init(frame: frame)
    addSubview(picture)
    selection.delegate = self
    #if os(macOS)
      picture.imageScaling = .scaleAxesIndependently
      addSubview(selection)
    #else
      picture.isUserInteractionEnabled = true
      picture.addInteraction(selection)
    #endif
  }

  required init?(coder: NSCoder) { nil }

  private func fit() {
    guard pixels.width > 0, pixels.height > 0 else { return }
    let scale = min(bounds.width / pixels.width, bounds.height / pixels.height)
    let w = pixels.width * scale
    let h = pixels.height * scale
    picture.frame = CGRect(x: bounds.midX - w / 2, y: bounds.midY - h / 2, width: w, height: h)
    #if os(macOS)
      selection.frame = picture.frame
    #endif
    selection.setContentsRectNeedsUpdate()
  }

  func show(_ name: String) {
    guard source != name else { return }
    source = name
    generation += 1
    work?.cancel()
    work = nil
    selection.preferredInteractionTypes = []
    selection.analysis = nil
    picture.image = nil
    pixels = .zero
    picture.frame = .zero
    #if os(macOS)
      selection.frame = .zero
    #endif
    guard !name.isEmpty else { return }
    work = Task { [weak self, generation] in
      guard let image = await readPage(name), self?.generation == generation else { return }
      self?.display(image)
      guard ImageAnalyzer.isSupported, let analyzer = self?.analyzer else { return }
      let result = try? await analyzer.analyze(
        image, orientation: .up, configuration: .init([.text]))
      guard let result, self?.generation == generation else { return }
      self?.selection.analysis = result
      self?.selection.preferredInteractionTypes = .textSelection
    }
  }

  private func display(_ image: CGImage) {
    pixels = CGSize(width: image.width, height: image.height)
    #if os(macOS)
      picture.image = NSImage(cgImage: image, size: pixels)
    #else
      picture.image = UIImage(cgImage: image)
    #endif
    fit()
  }
}
