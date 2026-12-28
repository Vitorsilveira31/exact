import UIKit

@MainActor let exactModule: ExactModule.Type = Playback.self

@MainActor private final class Playback: ExactModule, ExactHatchProvider {
  private var viewers: [ObjectIdentifier: UILargeContentViewerInteraction] = [:]

  func updateHatch(_ name: String, view: UIView, data: [String: String]) {
    if let glyph = data["glyph"] {
      view.showsLargeContentViewer = true
      view.scalesLargeContentImage = true
      view.largeContentTitle = view.accessibilityLabel
      view.largeContentImage = UIImage(systemName: glyph)
    } else if viewers[ObjectIdentifier(view)] == nil {
      let viewer = UILargeContentViewerInteraction()
      viewers[ObjectIdentifier(view)] = viewer
      view.addInteraction(viewer)
    }
  }

  func endHatch(_ name: String, view: UIView) {
    if let viewer = viewers.removeValue(forKey: ObjectIdentifier(view)) {
      view.removeInteraction(viewer)
    } else {
      view.showsLargeContentViewer = false
      view.scalesLargeContentImage = false
      view.largeContentTitle = nil
      view.largeContentImage = nil
    }
  }
}
