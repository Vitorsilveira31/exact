import UIKit

/// A grouped section beside the one that UIKit lays out with the same words.
extension NavigationChecks {
  /// The lines of a section label beside those of UIKit's own.
  private func checkWords(
    _ label: UILabel?, _ native: UICollectionView, _ kind: String, _ name: String
  ) {
    func find(_ view: UIView) -> UILabel? {
      view as? UILabel ?? view.subviews.lazy.compactMap(find).first
    }
    let cell = native.supplementaryView(forElementKind: kind, at: IndexPath(item: 0, section: 0))
    cell?.layoutIfNeeded()
    guard let label, let cell, let system = find(cell), let font = system.font else {
      return check(false, "missing \(name)")
    }
    let (ours, theirs) = (label.bounds.height, system.bounds.height)
    geometry.append(["words": name, "height": ours, "nativeHeight": theirs])
    check(abs(ours - theirs) <= 0.5, "\(name) is \(ours) points high, UIKit's \(theirs)")
    check(abs(label.font.pointSize - font.pointSize) < 0.01, "\(name) size")
  }
  /// The width that the top left corner of a white card misses in each pixel row.
  private func corner(_ card: UIView, _ page: UIView) -> [CGFloat] {
    let origin = card.convert(card.bounds, to: page).origin
    let format = UIGraphicsImageRendererFormat()
    (format.scale, format.preferredRange) = (3, .standard)
    let image = UIGraphicsImageRenderer(size: CGSize(width: 40, height: 10), format: format)
      .image { _ in
        page.drawHierarchy(
          in: page.bounds.offsetBy(dx: -origin.x, dy: -origin.y), afterScreenUpdates: true)
      }
    guard let bitmap = image.cgImage, let data = bitmap.dataProvider?.data,
      let bytes = CFDataGetBytePtr(data)
    else { return [] }
    let ground = CGFloat(bytes[0])
    return (0..<bitmap.height).map { y in
      (0..<bitmap.width).reduce(0) { sum, x in
        let value = CGFloat(bytes[y * bitmap.bytesPerRow + x * bitmap.bitsPerPixel / 8])
        return sum + min(1, max(0, (255 - value) / (255 - ground))) / 3
      }
    }
  }
  /// Compares the card, then calls `next` once the push has ended.
  func checkCard(
    _ host: SessionView, _ list: UIScrollView, _ heading: UILabel, _ page: UIView,
    _ next: @escaping () -> Void
  ) {
    guard let snapshot = host.snapshot,
      let label = host.views.values.compactMap({ $0 as? UILabel }).first(where: {
        $0.text == "Trail" && $0.isDescendant(of: list)
      }),
      let text = snapshot.node(label.tag), let row = snapshot.node(snapshot.parent(label.tag))
    else {
      check(false, "missing pushed card")
      return next()
    }
    // Use the same controller and allocation so both lists inherit the same margins.
    var sections = UICollectionLayoutListConfiguration(appearance: .insetGrouped)
    (sections.headerMode, sections.footerMode) = (.supplementary, .supplementary)
    let layout = UICollectionViewCompositionalLayout.list(using: sections)
    let native = UICollectionView(
      frame: list.convert(list.bounds, to: page), collectionViewLayout: layout)
    // Our views have a paint order.
    native.layer.zPosition = .greatestFiniteMagnitude
    page.addSubview(native)
    let cell = UICollectionView.CellRegistration<UICollectionViewListCell, String> {
      cell, _, title in
      var content = cell.defaultContentConfiguration()
      content.text = title
      cell.contentConfiguration = content
    }
    let source = UICollectionViewDiffableDataSource<Int, String>(collectionView: native) {
      view, path, title in
      view.dequeueConfiguredReusableCell(using: cell, for: path, item: title)
    }
    let footer = host.views.values.compactMap({ $0 as? UILabel }).first {
      $0.text?.hasPrefix("Choose a trail") == true && $0.isDescendant(of: list)
    }
    func words(_ kind: String, _ text: String?, _ look: UIListContentConfiguration)
      -> UICollectionView.SupplementaryRegistration<UICollectionViewListCell>
    {
      .init(elementKind: kind) { cell, _, _ in
        var content = look
        content.text = text
        cell.contentConfiguration = content
      }
    }
    let (top, end) = (
      UICollectionView.elementKindSectionHeader, UICollectionView.elementKindSectionFooter
    )
    var looks = (
      UIListContentConfiguration.groupedHeader(), UIListContentConfiguration.groupedFooter()
    )
    if #available(iOS 18, *) { looks = (.header(), .footer()) }
    let headers = words(top, heading.text, looks.0)
    let footers = words(end, footer?.text, looks.1)
    source.supplementaryViewProvider = { view, kind, path in
      view.dequeueConfiguredReusableSupplementary(
        using: kind == top ? headers : footers, for: path)
    }
    var data = NSDiffableDataSourceSnapshot<Int, String>()
    data.appendSections([0])
    data.appendItems(["Trail"])
    source.applySnapshotUsingReloadData(data)
    native.layoutIfNeeded()
    guard let item = native.cellForItem(at: IndexPath(item: 0, section: 0)) else {
      check(false, "missing native card")
      return next()
    }
    let margins = item.contentView.layoutMargins
    let edge = item.convert(item.bounds, to: page).minX + margins.left
    let title = label.convert(label.bounds, to: page).minX
    let header = heading.convert(heading.bounds, to: page).minX
    geometry.append([
      "listStart": native.frame.minX,
      "card": row.frame.width, "nativeCard": item.bounds.width,
      "inset": text.frame.minX, "nativeInset": margins.left, "title": title, "header": header,
      "nativeTitle": edge,
    ])
    checkWords(heading, native, top, "header")
    checkWords(footer, native, end, "footer")
    check(abs(row.frame.width - item.bounds.width) <= 0.5, "card width")
    check(abs(text.frame.minX - margins.left) <= 0.5, "inner cell margin")
    check(abs(title - edge) <= 0.5, "row label edge")
    check(abs(header - edge) <= 0.5, "section label edge")
    let card = sequence(first: label as UIView, next: \.superview).first {
      $0.layer.cornerRadius > 0
    }
    DispatchQueue.main.asyncAfter(deadline: .now() + 1) {
      let system = withExtendedLifetime(source) { self.corner(item, page) }
      native.removeFromSuperview()
      DispatchQueue.main.async {
        self.checkCorner(card, page, system)
        next()
      }
    }
  }
  /// The first ten points of the corner. Farther down UIKit's curve also depends on the row.
  private func checkCorner(_ card: UIView?, _ page: UIView, _ system: [CGFloat]) {
    let ours = card.map { corner($0, page) } ?? []
    geometry.append(["corner": ours, "nativeCorner": system])
    let differs = zip(ours, system).map { abs($0 - $1) }.max() ?? 99
    check(differs <= 1, "card corner differs by \(differs) points")
    // A new appearance paints every box again.
    let window = page.window
    let look = window?.overrideUserInterfaceStyle ?? .unspecified
    for next in [UIUserInterfaceStyle.dark, look] {
      window?.overrideUserInterfaceStyle = next
      window?.layoutIfNeeded()
      check(card?.layer.cornerCurve == .continuous, "card corner after a new appearance")
    }
  }
}
