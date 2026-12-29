import UIKit

@main @MainActor
struct Probe {
  private final class Counter { var value = 0 }
  private static let captures = Counter()
  static func didCapture() {
    precondition(Thread.isMainThread)
    captures.value += 1
  }

  // Do not share the production configuration factory with the oracle.
  static func reference(_ face: ButtonFace) -> UIButton.Configuration {
    var config: UIButton.Configuration
    switch face.style {
    case 1: config = .plain()
    case 2: config = .gray()
    case 3: config = .tinted()
    case 4: config = .filled()
    case 5: config = .borderless()
    case 6: config = .bordered()
    case 7: config = .borderedTinted()
    case 8: config = .borderedProminent()
    case 9: config = .glass()
    case 10: config = .prominentGlass()
    case 11: config = .clearGlass()
    case 12: config = .prominentClearGlass()
    default: fatalError("unexpected style")
    }
    config.titleLineBreakMode = .byWordWrapping
    switch face.size {
    case 1: config.buttonSize = .mini
    case 2: config.buttonSize = .small
    case 3: config.buttonSize = .medium
    case 4: config.buttonSize = .large
    default: fatalError("unexpected size")
    }
    return config
  }

  typealias Answer = (size: CGSize, baseline: CGFloat)

  static func worker(
    _ snapshot: ButtonSnapshot, _ face: ButtonFace, _ text: String,
    _ symbol: CGSize, _ width: CGFloat
  ) async -> Answer {
    await withCheckedContinuation { result in
      DispatchQueue.global(qos: .userInitiated).async {
        precondition(!Thread.isMainThread)
        let answer = snapshot.measure(face, title: text, symbol: symbol, width: Int32(width * 64))!
        result.resume(returning: answer)
      }
    }
  }

  /// The table of `title_insets` in engine/core-layout/src/flush.rs.
  static func checkTitleInsets() {
    let sizes: [(UIContentSizeCategory, CGFloat, CGFloat)] = [
      (.extraSmall, 14, 12), (.large, 17, 12), (.extraExtraExtraLarge, 23, 12),
      (.accessibilityMedium, 28, 14), (.accessibilityLarge, 33, 16),
      (.accessibilityExtraLarge, 40, 18), (.accessibilityExtraExtraLarge, 47, 20),
      (.accessibilityExtraExtraExtraLarge, 53, 22),
    ]
    for (category, body, side) in sizes {
      let button = UIButton(type: .system)
      button.traitOverrides.preferredContentSizeCategory = category
      button.updateTraitsIfNeeded()
      let font = UIFont.preferredFont(forTextStyle: .body, compatibleWith: button.traitCollection)
      precondition(font.pointSize == body, "\(category.rawValue): \(font.pointSize)")
      for style in UInt32(1)...12 {
        button.configuration = reference(ButtonFace(style: style, size: 3))
        button.configuration!.title = "Go"
        button.layoutIfNeeded()
        let insets = button.configuration!.contentInsets
        precondition(insets.leading == side && insets.trailing == side, "\(category.rawValue)")
      }
    }
  }

  static func check(_ snapshot: PublishedButtons, _ button: UIButton, _ key: UInt32) async {
    button.window?.updateTraitsIfNeeded()
    button.updateTraitsIfNeeded()
    var config = reference(ButtonFace(style: 4, size: 3))
    config.title = "1×"
    button.configuration = config
    let expected = button.sizeThatFits(CGSize(width: 4096, height: 4096))
    button.bounds.size = expected
    button.layoutIfNeeded()
    let label = button.titleLabel!
    let baseline = label.convert(CGPoint.zero, to: button).y + label.font.ascender
    let answer = await snapshot.read(key)
    let reader = button.window?.traitCollection.preferredContentSizeCategory ?? .unspecified
    let scale = button.traitCollection.displayScale
    precondition(scale > 0)
    print("button", reader.rawValue, key, answer.width, answer.height, "UIKit", expected)
    for (measured, actual) in [
      (answer.width, expected.width), (answer.height, expected.height),
      (answer.baseline, baseline),
    ] {
      precondition(
        abs(CGFloat(measured) - actual) * scale <= 1.00001,
        "wrong face at \(reader.rawValue), key \(key): \(answer) vs \(expected)")
    }
  }

  static func checkUnspecifiedSize() async {
    precondition(textSizeCategory(13) == nil)
    let session = SessionView()
    session.traitOverrides.preferredContentSizeCategory = .unspecified
    session.updateTraitsIfNeeded()
    let startup = Startup()
    try! ButtonEnvironment.install(session, startup.raw, false)
    let button = UIButton(type: .system)
    let reader = button.traitCollection.preferredContentSizeCategory
    for (key, category) in [
      (readerKey, reader), (extraSmallKey, .extraSmall),
      (xxxlKey, min(reader, .extraExtraExtraLarge)),
    ] {
      let drawn = textSizeTraits(session.traitCollection, upTo: textSizeCategory(key >> 8))
      precondition(drawn.preferredContentSizeCategory == category)
      button.traitOverrides.preferredContentSizeCategory = category
      await check(startup.measurement!, button, key)
    }
  }

  static func checkTextSizes() async {
    let window = UIWindow(frame: UIScreen.main.bounds)
    window.isHidden = false
    defer { window.isHidden = true }
    let session = SessionView(frame: window.bounds)
    window.addSubview(session)
    let startup = Startup()
    session.session = startup.raw
    defer { session.session = nil }
    let player = UIView()
    let nested = UIView()
    session.addSubview(player)
    player.addSubview(nested)
    let speed = UIButton(type: .system)
    let article = UIButton(type: .system)
    player.addSubview(speed)
    session.addSubview(article)
    let xxxl = UIContentSizeCategory.extraExtraExtraLarge
    for reader in [UIContentSizeCategory.large, xxxl, .accessibilityMedium] {
      window.traitOverrides.preferredContentSizeCategory = reader
      player.traitOverrides.preferredContentSizeCategory = min(reader, xxxl)
      nested.traitOverrides.preferredContentSizeCategory = .large
      window.updateTraitsIfNeeded()
      let before = captures.value
      if startup.measurement == nil {
        try! ButtonEnvironment.install(session, startup.raw, false)
      } else {
        ButtonEnvironment.refresh(session)
      }
      let snapshot = startup.measurement!
      let count = captures.value
      await check(snapshot, speed, xxxlKey)
      await check(snapshot, article, readerKey)
      nested.addSubview(speed)
      await check(snapshot, speed, largeKey)
      session.addSubview(speed)
      await check(snapshot, speed, readerKey)
      player.addSubview(speed)
      await check(snapshot, speed, xxxlKey)
      player.traitOverrides.remove(UITraitPreferredContentSizeCategory.self)
      await check(snapshot, speed, readerKey)
      await check(snapshot, article, readerKey)
      ButtonEnvironment.refresh(session)
      precondition(startup.measurement === snapshot)
      precondition(captures.value == count)
      precondition(count - before == Set([reader, min(reader, xxxl), .large, .extraSmall]).count)
    }
  }

  static func main() async {
    await checkDates()
    await checkUnspecifiedSize()
    await checkTextSizes()
    let toggle = UIButton(type: .system)
    toggle.setTitle("Indicators automatic", for: .normal)
    var face = UIButton.Configuration.bordered()
    face.title = "Indicators automatic"
    toggle.applySceneConfiguration(face)
    toggle.layoutIfNeeded()
    toggle.isHighlighted = true
    toggle.layoutIfNeeded()
    face = .filled()
    face.title = "Indicators fixed"
    toggle.applySceneConfiguration(face)
    toggle.layoutIfNeeded()
    toggle.isHighlighted = false
    toggle.layoutIfNeeded()
    precondition(toggle.titleLabel?.text == "Indicators fixed", "stale title after a tap")

    checkButtonStartup()
    checkTitleInsets()
    let scale = UIScreen.main.scale
    let faces = Set(
      (UInt32(1)...12).flatMap { style in
        (UInt32(1)...4).map { ButtonFace(style: style, size: $0) }
      })
    let captions = [
      ("", false), ("Go", false), ("Save a copy of the changes to this project", false), ("", true),
      ("Save", true), ("Done", false), ("العربية", false), ("שָׁלוֹם", false), ("👩🏽‍💻", false),
      ("مرحبا بكم في هذا التطبيق الجديد والرائع جدا اليوم", false),
      ("שָׁלוֹם עֲלֵיכֶם חֲבֵרִים יְקָרִים מְאֹד", false),
      ("สวัสดีครับ", false), ("नमस्ते दुनिया", false), ("안녕하세요", false),
      ("שלום", false), ("á", false), ("a\u{0301}", false), ("Save العربية", true),
      ("Save العربية", false), ("こんにちは世界のみなさん今日は", false), ("Add a little", false),
    ]
    let largest = [("Continue", false), ("Continue", true)]
    precondition(
      buttonConfiguration(style: 8, size: 0).buttonSize
        == UIButton.Configuration.borderedProminent().buttonSize)
    let bordered =
      captions + [
        ("Reveal character", false), ("Hide", false),
        ("Afficher le caractère", false), ("Masquer", false),
      ]
    let container = UIWindow(frame: CGRect(x: 0, y: 0, width: 390, height: 900))
    container.isHidden = false
    var checks = 0
    var failures = 0
    var fontSizes: [CGFloat] = []
    var smallFontSizes: [CGFloat] = []
    var maxError: CGFloat = 0
    for category in [UIContentSizeCategory.large, .accessibilityExtraLarge] {
      container.traitOverrides.preferredContentSizeCategory = category
      container.updateTraitsIfNeeded()
      let traits = UITraitCollection(traitsFrom: [
        UITraitCollection(displayScale: scale),
        UITraitCollection(preferredContentSizeCategory: category),
      ])
      let symbol = UIImage(systemName: "star.fill", compatibleWith: traits)!
      let before = captures.value
      let parts = (bordered + largest).flatMap { $0.0.components(separatedBy: " ") }.filter {
        !$0.isEmpty
      }
      let titles = Dictionary(uniqueKeysWithValues: faces.map { ($0, parts) })
      let snapshot = ButtonSnapshot(faces: titles, traits: traits, symbols: ["star": symbol])!
      precondition(captures.value == before + faces.count)
      precondition(
        ButtonSnapshot(faces: [ButtonFace(style: 13, size: 2): []], traits: traits) == nil)
      precondition(
        ButtonSnapshot(faces: [ButtonFace(style: 1, size: 5): []], traits: traits) == nil)
      precondition(
        snapshot.measure(ButtonFace(style: 1, size: 1), title: "Unknown", symbol: .zero, width: -1)
          == nil)
      for face in faces {
        var samples = face.style == 6 ? bordered : captions
        if face.style == 8 && face.size == 4 { samples += largest }
        for (text, image) in samples {
          let dimensions = image ? symbol.size : .zero
          let natural = await worker(snapshot, face, text, dimensions, -1)
          let minimum = await worker(snapshot, face, text, dimensions, 0)
          precondition(minimum.size.width <= natural.size.width + 1 / scale)
          let oracle = UIButton(type: .system)
          oracle.traitOverrides.preferredContentSizeCategory = category
          var config = reference(face)
          config.title = text.isEmpty ? nil : text
          config.image = image ? symbol : nil
          oracle.configuration = config
          container.addSubview(oracle)
          oracle.updateTraitsIfNeeded()
          oracle.layoutIfNeeded()
          let unconstrained = oracle.sizeThatFits(CGSize(width: 4096, height: 4096))
          let naturalError =
            scale
            * max(
              abs(unconstrained.width - natural.size.width),
              abs(unconstrained.height - natural.size.height))
          maxError = max(maxError, naturalError)
          if naturalError > 1.000001 {
            print(
              "NATURAL \(category.rawValue) \(face) \(text) image=\(image) \(natural) vs \(unconstrained)"
            )
            failures += 1
          }
          let mounted = UIButton(type: .system)
          mounted.traitOverrides.preferredContentSizeCategory = category
          var visible = buttonConfiguration(
            style: face.style, size: text == "Continue" ? 5 : face.size)
          visible.title = config.title
          visible.image = config.image
          // An authored accent changes the face's color, never its size.
          visible.baseBackgroundColor = .systemPink
          mounted.configuration = visible
          container.addSubview(mounted)
          mounted.updateTraitsIfNeeded()
          for width: CGFloat in [70, 80, 88.5, 89, 89.5, 112, 115, 148, 320] {
            let first = await worker(snapshot, face, text, dimensions, width)
            let identity = "\(category.rawValue) \(face) \(text) image=\(image) width=\(width)"
            let fit = oracle.sizeThatFits(CGSize(width: width, height: 4096))
            let expected = CGRect(x: 0, y: 0, width: min(width, fit.width), height: fit.height)
            oracle.frame = expected
            oracle.layoutIfNeeded()
            var baseline = expected.height
            if !text.isEmpty {
              let label = oracle.titleLabel!
              let font = label.font!
              let firstLine = label.convert(CGPoint.zero, to: oracle).y
              baseline = firstLine + font.ascender
              if category == .accessibilityExtraLarge, face == ButtonFace(style: 1, size: 2),
                width == 320, text == "Done" || text == "العربية"
              {
                print(
                  "\(text) font=\(font.pointSize) face=\(fit.height) label=\(label.bounds.height) baseline=\(baseline)"
                )
              }
              if face == ButtonFace(style: 1, size: 2) && text == "Go" && width == 320 {
                smallFontSizes.append(font.pointSize)
              }
              if face == ButtonFace(style: 1, size: 3) && text == "Go" && width == 320 {
                fontSizes.append(font.pointSize)
              }
            }
            let frame = CGRect(
              x: 0, y: 0, width: min(width, first.size.width), height: first.size.height)
            mounted.frame = frame
            mounted.layoutIfNeeded()
            for (actual, wanted) in [
              (frame.minX, expected.minX), (frame.minY, expected.minY),
              (frame.maxX, expected.maxX), (frame.maxY, expected.maxY), (first.baseline, baseline),
            ] {
              let error = abs(actual - wanted) * scale
              maxError = max(maxError, error)
              if error > 1.000001 {
                print(
                  "ERR \(identity) got \(first) expected \(expected) baseline \(baseline) label \(oracle.titleLabel!.frame)"
                )
                failures += 1
                break
              }
            }
            let warm = await worker(snapshot, face, text, dimensions, width)
            precondition(captures.value == before + faces.count, "warm capture")
            mounted.setNeedsLayout()
            mounted.layoutIfNeeded()
            let mountedFit = mounted.sizeThatFits(CGSize(width: width, height: 4096))
            let resize = max(
              abs(min(width, mountedFit.width) - mounted.bounds.width),
              abs(mountedFit.height - mounted.bounds.height))
            maxError = max(maxError, resize * scale)
            if warm != first || resize * scale > 1.000001 {
              print("RESIZE \(identity) \(mountedFit) vs \(mounted.bounds)")
              failures += 1
            }
            checks += 1
          }
          oracle.removeFromSuperview()
          mounted.removeFromSuperview()
        }
      }
    }
    precondition(fontSizes.count == 2 && fontSizes[1] > fontSizes[0], "text scale did not change")
    precondition(
      smallFontSizes.count == 2 && smallFontSizes[1] > smallFontSizes[0]
        && smallFontSizes[0] < fontSizes[0],
      "small button did not use native size-scaled font")
    print("scale=\(scale) maxErrorPixels=\(maxError) failures=\(failures)")
    if failures > 0 { return }
    print("BUTTON_METRICS_PASSED \(checks)")
  }
}
