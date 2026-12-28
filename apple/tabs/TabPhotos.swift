import UIKit

/// Shows an HTTPS image as a tab's icon (LLP 1172.007 E7). Only apps that can need one link this file.
extension TabBarHost {
  struct Photo: Equatable {
    let id: UInt32
    let generation: UInt32
    let source: String

    static func == (lhs: Photo, rhs: Photo) -> Bool {
      lhs.id == rhs.id && lhs.generation == rhs.generation
        && lhs.source.utf8.elementsEqual(rhs.source.utf8)
    }
  }

  struct Slot: Equatable {
    let points: CGFloat
    let scale: CGFloat

    init(_ traits: UITraitCollection) {
      points =
        traits.userInterfaceIdiom == .pad && traits.horizontalSizeClass == .regular ? 17 : 23
      scale = max(1, traits.displayScale)
    }
  }

  final class IconLoad {
    let photo: Photo
    let url: URL
    var ticket: UUID?
    var finished = false
    var decoded: UIImage?
    var corners: Radii = []

    init(_ photo: Photo, _ url: URL) {
      self.photo = photo
      self.url = url
    }
  }

  func syncIcons(_ tbc: UITabBarController, _ session: SessionView, rebuild: Bool) {
    let slot = Slot(tbc.traitCollection)
    let resized = iconSlot != slot
    iconSlot = slot
    for spec in currentItems {
      guard case .remote(let photo) = spec.symbol else { continue }
      let id = photo.id
      let paint: ExactScenePaint? = session.snapshot?.row(id, .paint)
      let corners = (paint.map(paintRadii) ?? []).map {
        (min($0.0, slot.points / 2), min($0.1, slot.points / 2))
      }
      if let load = iconLoads[id], !resized {
        if rebuild || !load.corners.elementsEqual(corners, by: ==) {
          load.corners = corners
          applyIcon(load, tbc, slot)
        }
        continue
      }
      if resized { cancelIcon(id, restoring: nil) }
      guard let url = URL(string: photo.source) else { continue }
      (session.views[id] as? SceneImageView)?.cancelImage()
      let load = IconLoad(photo, url)
      load.corners = corners
      iconLoads[id] = load
      applyIcon(load, tbc, slot)
      syncImageLoadSourceHook(session, id, photo.generation, 0, photo.source)
      let edge = ceil(slot.points * slot.scale)
      // Register the owner first. A memory hit completes inside load.
      let token = session.imageLoader.load(
        url, pixels: CGSize(width: edge, height: edge), fit: 3, scale: slot.scale
      ) { [weak self, weak session, weak load, weak tbc] result in
        guard let self, let session, let load, let tbc, self.iconLoads[id] === load,
          !load.finished
        else { return }
        load.finished = true
        load.ticket = nil
        switch result {
        case .success(let loaded):
          load.decoded = loaded.image
          self.applyIcon(load, tbc, slot)
          notifyImageLoadedHook(session, id, photo.generation, 0, photo.source, nil)
        case .failure:
          notifyImageFailedHook(session, id, photo.generation, 0, photo.source, nil)
        }
      }
      if !load.finished { load.ticket = token }
    }
  }

  func cancelIcon(_ id: UInt32, restoring session: SessionView?) {
    guard let load = iconLoads.removeValue(forKey: id) else { return }
    if let ticket = load.ticket { sessionView?.imageLoader.cancel(load.url, ticket) }
    // Another tab can disqualify the whole bar without changing this image row.
    if let scene = session?.snapshot, scene.node(id)?.generation == load.photo.generation,
      (scene.row(id, .covered) as ExactSceneCovered?) == nil
    {
      session?.imageFace(id)
    }
  }

  private func applyIcon(_ load: IconLoad, _ tbc: UITabBarController, _ slot: Slot) {
    guard let index = currentItems.firstIndex(where: { $0.symbol == .remote(load.photo) }) else {
      return
    }
    let spec = currentItems[index]
    let icon =
      load.decoded.map {
        Self.drawIcon($0, points: slot.points, scale: slot.scale, corners: load.corners)
      } ?? sessionView?.symbolImage("photo", points: slot.points)
    if #available(iOS 18.0, *) {
      guard tbc.tabs.indices.contains(index) else { return }
      let tab = tbc.tabs[index]
      tab.image = icon
      tab.title = spec.barTitle(for: icon)
    } else if slotControllers.indices.contains(index),
      let item = slotControllers[index].tabBarItem
    {
      item.image = icon
      item.title = spec.barTitle(for: icon)
    }
  }

  private static func drawIcon(_ image: UIImage, points: CGFloat, scale: CGFloat, corners: Radii)
    -> UIImage
  {
    let format = UIGraphicsImageRendererFormat()
    format.scale = scale
    let size = CGSize(width: points, height: points)
    let drawn = UIGraphicsImageRenderer(size: size, format: format).image { context in
      if !corners.isEmpty {
        context.cgContext.addPath(roundedBoxPath(0, 0, points, points, corners))
        context.cgContext.clip()
      }
      let fill = points / min(image.size.width, image.size.height)
      let (w, h) = (image.size.width * fill, image.size.height * fill)
      image.draw(in: CGRect(x: (points - w) / 2, y: (points - h) / 2, width: w, height: h))
    }
    return drawn.withRenderingMode(.alwaysOriginal)
  }
}
