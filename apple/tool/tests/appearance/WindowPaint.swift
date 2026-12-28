import UIKit

extension AppearanceChecks {
  func readViewportPaint(_ host: SessionView) {
    guard let window = host.window, let screen = window.rootViewController?.view,
      let revision = host.snapshot?.header.revision, let advance = button("Advance")
    else {
      check(false, "missing viewport or button")
      finish()
      return
    }
    func sample(_ style: UIUserInterfaceStyle, _ grouped: Bool) {
      window.overrideUserInterfaceStyle = style
      if #available(iOS 17, *) { window.updateTraitsIfNeeded() }
      window.layoutIfNeeded()
      let traits = screen.traitCollection
      let actual = colour(screen.backgroundColor, traits)?.map { Int(($0 * 255).rounded()) }
      let system = colour(.systemBackground, traits)?.map { Int(($0 * 255).rounded()) }
      let expected = grouped ? (style == .dark ? [0, 0, 0, 255] : [242, 242, 247, 255]) : system
      check(actual == expected, "window fill \(String(describing: actual))")
      check(host.frame == screen.safeAreaLayoutGuide.layoutFrame, "safe frame")
      check(hit(advance), "button hit")
    }
    if stage == 0 {
      sample(.light, true)
      sample(.dark, true)
    }
    sample(.light, stage == 0 || stage == 4)
    guard stage < 4 else {
      writePaint([
        "refusal": host.failure?.text ?? "", "failures": failures, "comparisons": comparisons,
      ])
      return
    }
    paintRevision = revision
    stage += 1
    advance.sendActions(for: .touchUpInside)
    DispatchQueue.main.async { self.next() }
  }
  func readWindowPaint(_ host: SessionView) {
    guard let snapshot = host.snapshot, let window = host.window else {
      check(false, "window paint did not mount")
      finish()
      return
    }
    let layers = host.layers
    var samples: [String: [String: [Int]]] = [:]
    func sample(_ stage: String) {
      if #available(iOS 17, *) { window.updateTraitsIfNeeded() }
      window.layoutIfNeeded()
      var reads: [String: [Int]] = [:]
      func read(_ key: String, _ ink: CGColor?) {
        guard let ink, let rgba = colour(UIColor(cgColor: ink), host.traitCollection) else {
          return
        }
        reads[key] = rgba.map { Int(($0 * 255).rounded()) }
      }
      for (id, layer) in layers where layer === host.layers[id] && layer.superlayer != nil {
        let name = snapshot.name(id)
        read(name, layer.backgroundColor)
        read(name + "-border", layer.borderColor)
        if name == "first" {
          let shadows = (layer.sublayers ?? []).filter { $0.shadowPath != nil }
          read("first-shadow", shadows.last?.shadowColor)
          read("first-under", shadows.first?.shadowColor)
          reads["inset-opacity"] = shadows.map { Int(($0.shadowOpacity * 255).rounded()) }
          // The first declared inset sits on top. Only its shadow may paint the spread.
          for (index, caster) in shadows.enumerated() {
            let y = caster.bounds.midY
            reads["caster-\(index)"] =
              [2, 6, 40].map { x in
                caster.shadowPath?.contains(CGPoint(x: x, y: y)) == true ? 1 : 0
              } + [caster.backgroundColor == nil && (caster as? CAShapeLayer)?.path == nil ? 1 : 0]
          }
        }
      }
      for id in host.views.keys where host.layers[id] == nil {
        guard let layer = host.directBoxPaint(id), layer.superlayer != nil else { continue }
        read(snapshot.name(id), layer.backgroundColor)
      }
      samples[stage] = reads
    }
    window.overrideUserInterfaceStyle = .light
    sample("initial")
    window.overrideUserInterfaceStyle = .dark
    sample("window dark")
    window.overrideUserInterfaceStyle = .light
    sample("window light")
    // A sheet can finish inheriting its appearance after the host's layout pass.
    // Only the card changes traits. Its controller and scene revision stay put.
    if let card = view("first") {
      for (style, stage) in [
        (UIUserInterfaceStyle.dark, "box dark"), (.unspecified, "box inherited"),
      ] {
        #if DEVELOPMENT
          let before = host.revisionWork["scope-paint"]?.count ?? 0
        #endif
        card.overrideUserInterfaceStyle = style
        sample(stage)
        #if DEVELOPMENT
          let paints = (host.revisionWork["scope-paint"] ?? []).dropFirst(before)
          check(paints.map(Int.init) == [card.tag], "\(stage) repainted \(paints)")
        #endif
      }
    }
    // Let the route inherit the new appearance after the session has laid out.
    if let button = button("Dark"),
      let route = sequence(first: button as UIResponder, next: \.next)
        .first(where: { $0 is UIViewController }) as? UIViewController
    {
      route.overrideUserInterfaceStyle = .light
      window.overrideUserInterfaceStyle = .dark
      sample("route pinned")
      route.overrideUserInterfaceStyle = .unspecified
      sample("route inherited")
    }
    func choose(_ labels: ArraySlice<String>) {
      guard let label = labels.first else {
        writePaint([
          "fills": samples, "refusal": host.failure?.text ?? "", "failures": failures,
          "systemDark": window.windowScene?.traitCollection.userInterfaceStyle == .dark,
          "inherits": window.overrideUserInterfaceStyle == .unspecified,
        ])
        return
      }
      button(label)?.sendActions(for: .touchUpInside)
      DispatchQueue.main.async {
        sample(label)
        choose(labels.dropFirst())
      }
    }
    choose(["Light", "Dark", "System"])
  }
  func readPaintColours(_ host: SessionView) {
    guard let snapshot = host.snapshot else { return }
    let revision = snapshot.header.revision
    if paintRevision == revision {
      paintTicks += 1
      if paintTicks >= 100 {
        check(false, "paint colour revision did not settle")
        finish()
        return
      }
      DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) { self.next() }
      return
    }
    if CommandLine.arguments.contains("--paint-viewport") {
      readViewportPaint(host)
      return
    }
    var borders: [String: [Int]] = [:]
    for id in snapshot.all {
      let name = snapshot.name(id)
      guard name == "Uniform border" || name == "Separator",
        let layer = host.layers[id],
        let ink = layer.borderColor ?? layer.sublayers?.first?.backgroundColor,
        let rgba = colour(UIColor(cgColor: ink), host.traitCollection)
      else { continue }
      borders[name] = rgba.map { Int(($0 * 255).rounded()) }
    }
    if paintRevision == nil {
      paintRevision = revision
      lightBorders = borders
      guard let toggle = button("Dark paint") else {
        check(false, "paint scheme button missing")
        finish()
        return
      }
      toggle.sendActions(for: .touchUpInside)
      DispatchQueue.main.async { self.next() }
      return
    }
    writePaint(["light": lightBorders, "dark": borders, "refusal": host.failure?.text ?? ""])
  }
}
