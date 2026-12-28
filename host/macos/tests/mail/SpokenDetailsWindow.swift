extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func element(_ name: String) -> NSAccessibilityProtocol? {
      let view = host.testIds.first { $0.value == name }.flatMap { host.views[$0.key] }
      if let reader = (view as? SceneTextView).flatMap(MacParagraph.reader) { return reader }
      return view.flatMap(NSAccessibility.unignoredDescendant) as? NSAccessibilityProtocol
    }
    /// What VoiceOver is told to say, with `<>` around spelled letters and `{}` around punctuation.
    func speech(_ name: String) -> String {
      guard let element = element(name) else { return "no \(name)" }
      var text: NSAttributedString?
      if [.staticText, .textArea].contains(element.accessibilityRole()) {
        let value = element.accessibilityValue() as? String ?? ""
        text = element.accessibilityAttributedString(
          for: NSRange(location: 0, length: value.utf16.count))
      } else {
        let spoken = NSAccessibility.Attribute(rawValue: "AXAttributedDescription")
        let object = element as! NSObject
        if object.accessibilityAttributeNames().contains(spoken) {
          text = object.accessibilityAttributeValue(spoken) as? NSAttributedString
        }
      }
      guard let text else { return "plain \(element.accessibilityLabel() ?? "-")" }
      var said = ""
      text.enumerateAttributes(in: NSRange(location: 0, length: text.length)) { keys, range, _ in
        let words = text.attributedSubstring(from: range).string
        let marks =
          keys[.init("AXSpellOut")] != nil
          ? ("<", ">") : keys[.init("AXPunctuation")] != nil ? ("{", "}") : ("", "")
        said += marks.0 + words + marks.1
      }
      return said
    }
    func details() -> [String] {
      let content = element("card").flatMap { MacAccessDetails.held($0 as AnyObject) }
      return (content ?? []).map { "\($0.label): \($0.value)" }
    }
    // An optimised build drops the message of a precondition.
    func require(_ ready: Bool, _ reason: String) {
      if !ready { fatalError(reason) }
    }
    func check(_ step: Int, _ word: String, _ content: [String]) {
      let deadline = Date().addingTimeInterval(8)
      while speech("word") != word || details() != content {
        if Date() > deadline { fatalError("step \(step): \(speech("word")), \(details())") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      for (name, said) in [
        ("line", "Let’s eat, {Grandma!}"), ("nested", "<ab> cd"),
        ("selectable", "Spell <cat> again"),
        ("button", step == 1 ? "plain Spell cat" : "Spell <cat>"), ("card", "猫, <Cat>"),
        ("next", "plain Next"),
      ] {
        require(speech(name) == said, "step \(step): \(name) says \(speech(name))")
      }
      // AppKit reads the attribute names of a text for its level, and the level for its role.
      let title = element("title")
      require(
        title?.accessibilityRole()?.rawValue == "AXHeading",
        "the title is \(title?.accessibilityRole()?.rawValue ?? "nothing")")
      require(title?.accessibilityValue() as? Int == 1, "the heading has no level")
      let actions = (element("card")?.accessibilityCustomActions() ?? []).map(\.name)
      require(actions == ["Next"], "step \(step): the card offers \(actions)")
      // The list is part of the card. VoiceOver stops at neither the list nor its texts.
      let list = host.testIds.first { $0.value == "history" }?.key
      require(
        list.map { host.snapshot!.isAccessibilityHidden($0) } != false, "the list is read twice")
    }
    func next() {
      let button = host.testIds.first { $0.value == "next" }!.key
      require(host.performAccessiblePress(button), "Next does not press")
    }
    let kind = "Kind: Cat"
    let steps: [(String, [String])] = [
      ("<cat>", ["Seen: 12 times", kind]), ("plain A cat sat", ["Seen: 13 times", kind]),
      ("<cat>", []), ("<cat>", ["Seen: 15 times", kind]), ("<cat>", []),
    ]
    for (step, (word, content)) in steps.enumerated() {
      if step > 0 { next() }
      check(step, word, content)
    }
    window.orderOut(nil)
  }
}
