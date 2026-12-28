extension Anchor {
  private func probe() {
    Task { @MainActor in
      guard let scene = window?.windowScene else { return }
      precondition(controller?.view.window?.windowScene === scene && registration != nil)
      let app = UIApplication.shared
      let others = app.connectedScenes.compactMap { $0 as? UIWindowScene }.filter {
        $0 !== scene && $0.session.role == .windowApplication
      }
      guard let other = others.first else {
        app.activateSceneSession(for: .init()) { error in fatalError(error.localizedDescription) }
        return
      }
      let first = other.windows.flatMap(descendants).compactMap { $0 as? Anchor }.first!
      precondition(first.controller?.view.window?.windowScene === other)
      while scene.activationState != .foregroundActive { await tick() }
      signal("connect")

      // UIKit chooses which window's accessory to present.
      let asked = await projection("Two plus three?", "")
      let shown = [self, first].first { $0.feed === asked.feed }!
      let hidden = shown === self ? first : self
      let parallel = hidden.feed.connect()
      shown.press("Reveal")
      let revealed = await projection("Two plus three?", "Five")
      precondition(revealed.feed === shown.feed)
      precondition(texts(parallel) == ["Two plus three?", ""])

      signal("disconnect")
      while external != nil { await tick() }
      precondition(texts(revealed.slide) == [nil, nil])
      // Advance both windows, because UIKit can present either one next.
      shown.press("Grade and advance")
      hidden.press("Grade and advance")
      while texts(parallel) != ["Three plus four?", ""] { await tick() }

      signal("reconnect")
      let resumed = await projection("Three plus four?", "")
      let last = [self, first].first { $0.feed === resumed.feed }!
      last.retire()
      precondition(last.registration == nil && texts(resumed.slide) == [nil, nil])
      signal("result")
    }
  }

  private func press(_ label: String) {
    let button = descendants(window!).compactMap { $0 as? UIControl }.first {
      $0.accessibilityLabel == label
    }!
    button.sendActions(for: .touchUpInside)
  }

  private func signal(_ name: String) {
    try! "visible".write(
      to: URL.documentsDirectory.appending(path: name), atomically: true, encoding: .utf8)
  }

  private func tick() async {
    try! await Task.sleep(for: .milliseconds(60))
  }

  private var external: UIScene? {
    UIApplication.shared.connectedScenes.first {
      $0.session.role == .windowExternalDisplayNonInteractive
    }
  }

  /// Waits until the external display shows these texts. UIKit can connect the scene, drop it and
  /// connect it again when a display powers on, so each pass reads the scene that is there.
  private func projection(_ question: String, _ answer: String) async -> (slide: Slide, feed: Feed)
  {
    while true {
      if let delegate = external?.delegate as? ProjectorScene, let window = delegate.window,
        let feed = delegate.source
      {
        precondition(!window.isUserInteractionEnabled)
        let slide = window.rootViewController as! Slide
        if texts(slide) == [question, answer] { return (slide, feed) }
      }
      await tick()
    }
  }

  private func descendants(_ root: UIView) -> [UIView] {
    [root] + root.subviews.flatMap(descendants)
  }

  /// The question and the answer of a slide, which holds nothing that a person can press.
  private func texts(_ slide: Slide) -> [String?] {
    let views = descendants(slide.view)
    precondition(!slide.view.isUserInteractionEnabled && !views.contains { $0 is UIControl })
    let labels = views.compactMap { $0 as? UILabel }
    precondition(labels[1].isHidden == (labels[1].text?.isEmpty != false))
    return labels.map(\.text)
  }
}

extension ProjectorScene {
  fileprivate var source: Feed? { feed }
}
