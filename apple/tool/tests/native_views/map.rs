//! A map with controls laid over it.
use super::*;

#[cfg(target_os = "macos")]
#[test]
#[ignore = "drives a native surface and a glass button on an owned iOS simulator"]
fn a_labeled_surface_keeps_its_controls_and_the_overlay_keeps_its_symbol(
) -> exact_apple_tool::Result<()> {
    map_overlay(
        "map",
        r#"routes nav:
  map "/"
"#,
        r#"main viewport-fit="cover" interactive-widget="resizes-visual" navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0 -exact-safe-area-ignore="container":"#,
    )
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "drives a map with only a button-owned conditional on an owned iOS simulator"]
fn a_map_without_navigation_keeps_its_conditional_button_caption() -> exact_apple_tool::Result<()> {
    map_overlay(
        "plain-map",
        "",
        r#"main viewport-fit="cover" interactive-widget="resizes-visual" width="100%" height="100%":
      column width="100%" height="100%":
        column position="absolute" inset=0 -exact-safe-area-ignore="container":"#,
    )
}

#[cfg(target_os = "macos")]
fn map_overlay(fixture: &str, routes: &str, root: &str) -> exact_apple_tool::Result<()> {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path();
    fs::create_dir_all(app.join("modules/apple")).unwrap();
    fs::write(
        app.join("app.json"),
        r#"{"name":"Map","app":{"id":"dev.exact.map","name":"Map"},"modules":["map-surface"]}"#,
    )
    .unwrap();
    let source = app.join("app.contract");
    fs::write(&source, format!(r#"{routes}component App:
  state intro = "   "
  state open = false
  action toggle:
    open = !open
  view:
    {root}
          map-surface aria-label=(open ? "Selected landmarks" : "Every landmark") flex=1 width="100%" -exact-safe-area-ignore="container keyboard"
          column position="absolute" left=32 top=110 gap=12:
            button press=toggle width=62 height=46 aria-label="Plain glyph":
              image (open ? "symbol:close" : "symbol:sf/star.fill") -exact-tint-color="light-dark(#ff0055, #00ff55)"
            button press=toggle buttonStyle="filled" width=152 height=46:
              if !open:
                image "symbol:sf/map.fill" font-size=24 font-weight=700 -exact-tint-color="light-dark(#ff0055, #00ff55)"
              text intro font-size=36 color="red"
              text "  Trail  " font-size=14 font-weight=400 color="light-dark(#0000ff, #00ff00)"
            button press=toggle width=152 height=46:
              image (open ? "symbol:sf/exact.unavailable" : "symbol:sf/map.fill") font-size=24 font-weight=700
              text intro font-size=36 color="red"
              text "  Park  " font-size=14 font-weight=400 color="light-dark(#0000ff, #00ff00)"
          column position="absolute" left=32 top=300 align-items="flex-start":
            button press=toggle buttonStyle="prominent-glass":
              text (open ? "View Directions" : "Learn More")
          column position="absolute" left=32 top=370 align-items="flex-start":
            button press=toggle padding=0:
              text (open ? "Select All" : "Select")
          column position="absolute" left=32 top=430 align-items="flex-start":
            button press=toggle padding-inline=4:
              text "Select"
          column position="absolute" left=32 top=490 align-items="flex-start":
            button press=toggle padding-block=3:
              text "Select"
          column position="absolute" left=32 top=550 align-items="flex-start":
            button press=toggle:
              text "Select"
          column position="absolute" inset=0 pointer-events="none" padding-bottom="var(--exact-safe-area-inset-bottom, 0px)":
            column flex=1 position="relative" pointer-events="none":
              column position="absolute" right=16 bottom=16 width=74 align-items="center" glassGroup=16 pointer-events="auto":
                button press=toggle buttonStyle="glass" width=48 height=46 aria-label=(open ? "Hide badges" : "Show badges"):
                  image (open ? "symbol:close" : "symbol:sf/hexagon.fill") font-size=17 font-weight=500
"#)).unwrap();
    fs::write(app.join("modules/apple/Map.swift"), r#"import UIKit
let exactModule: ExactModule.Type = MapModule.self
final class MapModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    ["map-surface": ExactNativeFactory(for: MapModule.self) { _, _, events in MapSurface(events: events) }]
  }
}
final class MapSurface: ExactNativeInstance {
  private let surface = UIButton()
  private weak var original: UIButton?
  private weak var originalTrail: UIButton?
  private var failures: [String] = []
  override var view: UIView { surface }
  override init(events: ExactNativeEvents) {
    super.init(events: events)
    surface.isAccessibilityElement = true
    surface.accessibilityLabel = "Map controls"
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) { [weak self] in self?.check(0) }
  }

  private func check(_ step: Int) {
    guard let window = surface.window, let box = surface.superview else { return }
    window.layoutIfNeeded()
    let open = step == 2
    let dark = window.traitCollection.userInterfaceStyle == .dark
    if step > 0 && window.traitCollection.userInterfaceStyle != window.overrideUserInterfaceStyle {
      failures.append("appearance did not switch")
    }
    let tint = UIColor(red: dark ? 0 : 1, green: dark ? 1 : 0, blue: 1/3, alpha: 1)
    let label = open ? "Selected landmarks" : "Every landmark"
    if box.isAccessibilityElement || box.accessibilityLabel != label
        || !surface.isAccessibilityElement || surface.accessibilityLabel != "Map controls" {
      failures.append("map control hidden or mislabeled")
    }
    if step == 0 {
      if surface.convert(surface.bounds, to: window) != window.bounds
          || surface.safeAreaInsets != window.safeAreaInsets {
        failures.append("native safe area")
      }
      let mid = CGPoint(x: window.bounds.midX, y: window.bounds.midY)
      guard let hit = window.hitTest(mid, with: nil) as? UIButton, hit === surface else {
        finish("overlay blocked the map")
        return
      }
      var received = false
      hit.addAction(UIAction { _ in received = true }, for: .touchUpInside)
      hit.sendActions(for: .touchUpInside)
      if !received { failures.append("map control missed the press") }
    }
    guard let plain = window.hitTest(CGPoint(x: 63, y: 133), with: nil) as? UIButton,
          let trail = window.hitTest(CGPoint(x: 108, y: 191), with: nil) as? UIButton else {
      finish("plain or mixed button hit")
      return
    }
    if !shows(open ? "xmark" : "star.fill", on: plain, tint: tint) { failures.append("plain symbol at step \(step)") }
    if step == 0 { originalTrail = trail }
    if originalTrail !== trail { failures.append("conditional button remounted") }
    if trail.configuration?.title != "Trail"
        || (open ? trail.configuration?.image != nil : !shows("map.fill", on: trail, tint: tint)) {
      failures.append("title and conditional symbol")
    }
    let glyph = UIImage.SymbolConfiguration(font: .systemFont(ofSize: 24, weight: .bold))
    if !open && trail.configuration?.preferredSymbolConfigurationForImage != glyph {
      failures.append("symbol size or weight")
    }
    if trail.titleLabel?.font != UIFont.systemFont(ofSize: 14, weight: .regular) {
      failures.append("title size or weight")
    }
    guard let park = window.hitTest(CGPoint(x: 108, y: 249), with: nil) as? UIButton else {
      finish("plain caption hit")
      return
    }
    for (name, ink) in [
      ("styled", trail.configuration?.baseForegroundColor),
      ("plain", park.configuration?.baseForegroundColor ?? park.titleColor(for: .normal)),
    ] {
      var red: CGFloat = 0, green: CGFloat = 0, blue: CGFloat = 0, alpha: CGFloat = 0
      if ink?.resolvedColor(with: window.traitCollection).getRed(&red, green: &green, blue: &blue, alpha: &alpha) != true
          || red > 0.01 || abs(green - (dark ? 1 : 0)) > 0.01
          || abs(blue - (dark ? 0 : 1)) > 0.01 || alpha < 0.99 {
        failures.append("\(name) title ink at step \(step)")
      }
    }
    if park.titleLabel?.text != "Park" || park.titleLabel?.font != UIFont.systemFont(ofSize: 14, weight: .regular)
        || (open ? park.configuration?.image != nil : !shows("map.fill", on: park)) {
      failures.append("unavailable symbol changed the title at step \(step)")
    }
    guard let more = window.hitTest(CGPoint(x: 56, y: 316), with: nil) as? UIButton,
        let title = more.titleLabel, more !== surface else {
      finish("automatic caption hit")
      return
    }
    let expected = open ? "View Directions" : "Learn More"
    let preferred = more.intrinsicContentSize
    let text = title.intrinsicContentSize
    if more.configuration?.title != expected || abs(more.bounds.width - preferred.width) > 1
        || abs(more.bounds.height - preferred.height) > 1
        || title.bounds.width + 1 < text.width || abs(title.bounds.height - text.height) > 1 {
      failures.append("caption \(expected) frame \(more.bounds.size) preferred \(preferred) label \(title.bounds.size) text \(text)")
    }
    if trail.bounds.size != CGSize(width: 152, height: 46) { failures.append("fixed frame") }
    func caption(_ y: CGFloat) -> UIButton? {
      window.hitTest(CGPoint(x: 42, y: y + 10), with: nil) as? UIButton
    }
    guard let bare = caption(370), let inline = caption(430), let block = caption(490),
          let standard = caption(550), let title = bare.titleLabel, let caption = standard.titleLabel else {
      finish("padded button hit")
      return
    }
    let textSize = caption.intrinsicContentSize
    if title.text != (open ? "Select All" : "Select")
        || bare.bounds.width < title.intrinsicContentSize.width
        || bare.bounds.width - title.intrinsicContentSize.width > 1
        || title.bounds.height > title.font.lineHeight + 1
        || abs(bare.bounds.height - title.intrinsicContentSize.height) > 1
        || abs(inline.bounds.width - textSize.width - 8) > 1
        || abs(block.bounds.height - textSize.height - 6) > 1
        || inline.bounds.height != standard.bounds.height || block.bounds.width != standard.bounds.width
        || standard.bounds.height <= textSize.height || standard.bounds.width <= textSize.width {
      failures.append("button padding title \(textSize) zero \(bare.bounds.size) inline \(inline.bounds.size) block \(block.bounds.size) default \(standard.bounds.size)")
    }
    let safe = window.safeAreaLayoutGuide.layoutFrame
    let point = CGPoint(x: safe.maxX - 53, y: safe.maxY - 39)
    guard let button = window.hitTest(point, with: nil) as? UIButton, button !== surface else {
      finish("badge hit")
      return
    }
    if step == 0 { original = button }
    if original !== button { failures.append("button remounted") }
    if button.accessibilityLabel != (open ? "Hide badges" : "Show badges")
        || abs(button.convert(button.bounds, to: window).maxY - (safe.maxY - 16)) > 0.5 {
      failures.append("badge placement or state at step \(step)")
    }
    let symbol = open ? "xmark" : "hexagon.fill"
    if !shows(symbol, on: button) {
      failures.append("missing badge symbol at step \(step)")
    }
    if step == 3 { finish(nil); return }
    if step == 0 {
      window.overrideUserInterfaceStyle = dark ? .light : .dark
    } else {
      button.sendActions(for: .touchUpInside)
    }
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { [weak self] in self?.check(step + 1) }
  }

  private func shows(_ name: String, on button: UIButton, tint: UIColor? = nil) -> Bool {
    guard let config = button.configuration, let icon = config.image,
          let symbol = UIImage(systemName: name, compatibleWith: button.traitCollection),
          let face = button.imageView, face.image != nil, face.alpha > 0,
          !face.isHidden, !face.bounds.isEmpty else { return false }
    // A trait change can leave two equivalent symbols with different image identities.
    func glyph(_ image: UIImage) -> Data? {
      UIGraphicsImageRenderer(size: symbol.size).image { _ in
        image.withTintColor(.black, renderingMode: .alwaysOriginal).draw(at: .zero)
      }.pngData()
    }
    guard let expected = glyph(symbol), glyph(icon) == expected else { return false }
    if let tint {
      guard let ink = config.imageColorTransformer?(.black).resolvedColor(with: button.traitCollection),
            ink.isEqual(tint) else { return false }
    }
    return button.bounds.contains(face.convert(face.bounds, to: button))
  }

  private func finish(_ error: String?) {
    if let error { failures.append(error) }
    let url = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0].appendingPathComponent("result")
    let result = failures.isEmpty ? "visible" : failures.joined(separator: ", ")
    try? result.write(to: url, atomically: true, encoding: .utf8)
  }
}
"#).unwrap();
    run_native_panel(&source, fixture)
}
