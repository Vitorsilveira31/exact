import SwiftUI

@main struct TitleSurfaceProbe {
  @MainActor static func main() {
    let session = UIView()
    let surface = ExactTitleSurface(session: session)
    var changes = 0
    var noticed: CGSize?
    let observer = surface.objectWillChange.sink {
      changes += 1
      noticed = surface.measure(width: 180)
    }
    defer { observer.cancel() }
    var failures = 0
    func check(_ ok: Bool, _ name: String) {
      if !ok {
        print("Failed", name)
        failures += 1
      }
    }
    check(surface.measure(width: nil) == nil, "unpublished")
    let empty = RecycleProbeLabel()
    let other = ExactTitleSurface(session: UIView())
    empty.font = .systemFont(ofSize: 25)
    empty.text = ""
    let reads = empty.reads
    other.publish(empty)
    other.publish(empty)
    check(empty.reads == reads, "empty attributed read")
    let styled = TypographyLabel()
    let paragraph = NSMutableParagraphStyle()
    paragraph.minimumLineHeight = 31.25
    paragraph.maximumLineHeight = 31.25
    paragraph.lineBreakMode = .byWordWrapping
    styled.numberOfLines = 0
    styled.attributedText = NSAttributedString(
      string: "A tracked release-123 title wraps across multiple lines",
      attributes: [.paragraphStyle: paragraph, .kern: 2, .font: UIFont.systemFont(ofSize: 17)])
    styled.wrapHints = true
    surface.publish(styled)
    let scale = session.traitCollection.displayScale
    let height = styled.sizeThatFits(CGSize(width: 180, height: CGFloat.greatestFiniteMagnitude))
      .height
    print("Styled", height, surface.measure(width: 180) as Any, noticed as Any)
    check(noticed == surface.measure(width: 180), "first notice")
    check(surface.measure(width: 180)?.height == ceil(height * scale) / scale, "whole lines")
    for width in [57, 96, 120, 150] as [CGFloat] {
      let native = styled.sizeThatFits(CGSize(width: width, height: .greatestFiniteMagnitude))
      check(
        surface.measure(width: width)?.height == ceil(native.height * scale) / scale, "wrap hints")
    }
    let title = UILabel()
    session.addSubview(title)
    title.text = "Hi"
    title.lineBreakMode = .byCharWrapping
    title.numberOfLines = 0
    surface.publish(title)
    check(noticed == surface.measure(width: 180), "plain notice")
    check(
      surface.measure(width: 320) == title.sizeThatFits(CGSize(width: 320, height: 500)),
      "short title")
    surface.publish(title)
    check(changes == 2, "unchanged")
    title.lineBreakMode = .byWordWrapping
    title.text = "The next train to the city leaves in ten minutes"
    func publish(_ category: UIContentSizeCategory) {
      let traits = UITraitCollection(preferredContentSizeCategory: category)
      title.font = .preferredFont(forTextStyle: .body, compatibleWith: traits)
      surface.publish(title)
    }
    publish(.large)
    let host = UIHostingController(rootView: ExactTitleView(surface: surface))
    if #available(iOS 16.4, *) { host.safeAreaRegions = [] }
    func fit(_ width: CGFloat) -> CGSize {
      host.sizeThatFits(in: CGSize(width: width, height: .infinity))
    }
    let ideal = fit(.infinity)
    let narrow = fit(180)
    let wide = fit(320)
    let minimum = fit(0)
    print(ideal, narrow, wide, minimum)
    check(ideal.width > 320 && ideal.height > 0, "ideal")
    check(narrow.width <= 180 && wide.width <= 320, "bounded")
    check(narrow.height > wide.height && wide.height > ideal.height, "wrap")
    check(surface.measure(width: nil) == ideal, "ideal proposal")
    check(minimum.width > 0 && minimum.width < 180 && minimum.height > narrow.height, "minimum")
    check(surface.measure(width: .nan) == nil, "invalid")
    check(session.bounds.size == .zero, "no speculative placement")
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 180, height: 500))
    window.rootViewController = host
    window.isHidden = false
    func placed(_ size: CGSize) -> Bool {
      let deadline = Date().addingTimeInterval(3)
      func matches() -> Bool {
        session.bounds.height == size.height
          && abs(session.bounds.width - size.width) <= 1.01 / scale
      }
      while !matches() && Date() < deadline {
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
      print("Placement", session.bounds.size, size)
      return matches()
    }
    check(placed(narrow), "first placement")
    publish(.accessibilityLarge)
    let enlarged = surface.measure(width: 180)!
    check(enlarged.height > narrow.height && placed(enlarged), "automatic placement")
    check(title.sizeThatFits(CGSize(width: 180, height: 500)).height == enlarged.height, "native")
    title.text = "Recycled"
    check(surface.measure(width: 180) == enlarged, "detached")
    surface.publish(nil)
    check(noticed == nil && changes == 5, "removal")
    exit(failures == 0 ? 0 : 1)
  }
}
