#if os(macOS)
  import AppKit
  typealias EdgePhoto = NSView
#else
  import UIKit
  typealias EdgePhoto = UIImageView

  // Symbol alignment guides belong to text layout. Pin the actual image bounds.
  private final class SharpPhoto: UIImageView {
    override var alignmentRectInsets: UIEdgeInsets { .zero }
  }
#endif

@MainActor
func mountImageEdges(_ box: SceneImageView, _ edges: UInt32) -> (EdgeView, EdgePhoto)? {
  guard #available(iOS 26, tvOS 26, visionOS 26, macOS 26, *),
    edges != 0, box.window != nil
  else { return nil }
  #if os(macOS)
    let background = NSBackgroundExtensionView()
    let photo = NSView()
    photo.wantsLayer = true
    photo.layer?.masksToBounds = true
    photo.setAccessibilityElement(false)
    background.setAccessibilityElement(false)
  #else
    let background = UIBackgroundExtensionView()
    background.isUserInteractionEnabled = false
    background.accessibilityElementsHidden = true
    let photo = SharpPhoto()
    photo.clipsToBounds = true
  #endif
  background.automaticallyPlacesContentView = false
  background.contentView = photo
  background.translatesAutoresizingMaskIntoConstraints = false
  photo.translatesAutoresizingMaskIntoConstraints = false
  box.addSubview(background)
  box.edgeBindings = bindEdgeBands(box, edges, background, photo)
  return (background, photo)
}
