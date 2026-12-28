extension MultilineLineHeightMain {
  /// Room goes between lines only, and every line keeps the height that it has without the room.
  static func lineRooms() {
    let scale = UIScreen.main.scale
    let room: Float = 4
    func opened(_ line: Float?) -> Float {
      -Float(bitPattern: UInt32((line ?? 0) * 64) << 15 | UInt32(room * 64))
    }
    for size: Float in [17, 28, 53] {
      for (runs, lines): ([GapRun], Int) in [
        ([GapRun(text: "山", family: 0, size: size)], 1),
        ([GapRun(text: "山\n川\n海", family: 0, size: size)], 3),
        ([GapRun(text: "H", size: size)], 1),
        ([GapRun(text: "H\nH\nH", size: size)], 3),
        ([GapRun(text: "H\n", size: size), GapRun(text: "H", size: size)], 2),
        ([GapRun(text: "H\n", size: size), GapRun(text: "H", family: 0, size: size)], 2),
      ] {
        let view = SessionView()
        let label = TypographyLabel()
        label.font = gapFont(runs[0].family, CGFloat(size))
        label.textColor = .black
        for (clamp, line): (UInt32, Float?) in [(0, nil), (2, nil), (0, 75), (2, 75)] {
          let name = "\(runs.map(\.text)) of \(size) on \(line ?? 0) clamped to \(clamp)"
          let between = room * Float((clamp == 0 ? lines : min(lines, Int(clamp))) - 1)
          var p = ExactSceneMeasureParagraph()
          p.whitespace = SceneKernelWhiteSpace.preline.rawValue
          p.clamp = clamp
          let own = gapMeasure(runs, p, height: line)
          let open = gapMeasure(runs, p, height: opened(line))
          check(
            abs(open.height - own.height - between) < 0.01 && open.baseline == own.baseline,
            "line room over \(name) measured \(open.height) at \(open.baseline), lines \(own)")
          let (off, offOpen) = (
            gapMeasure(runs, p, height: line, worker: true),
            gapMeasure(runs, p, height: opened(line), worker: true)
          )
          check(
            abs(offOpen.height - off.height - between) < 0.01 && offOpen.baseline == off.baseline,
            "worker line room over \(name) measured \(offOpen.height), lines \(off.height)")

          gapRuns = runs
          view.snapshot!.style.whitespace = p.whitespace
          view.snapshot!.style.clamp = clamp
          func ink(_ m: ExactSceneMetrics, _ height: Float?, below: CGFloat = 0) -> CGFloat {
            view.snapshot!.style.line_height_set = height == nil ? 0 : 1
            view.snapshot!.style.line_height = height ?? 0
            view.applyTypography(label, 1, text: runs[0].text)
            label.bounds = CGRect(x: 0, y: 0, width: 80, height: CGFloat(m.height) + below)
            return inkEdge(label, scale)
          }
          let (closed, last) = (ink(own, line), ink(open, opened(line)))
          check(
            closed > 0 && abs(last - closed - CGFloat(between)) < 0.01,
            "line room drew \(name) at \(last), its lines at \(closed)")
          let tall = ink(open, opened(line), below: 10)
          check(tall == last, "line room drew \(name) at \(tall) in a taller box, not \(last)")

          p.trim = SceneKernelTextBoxTrim.trimboth.rawValue
          p.edge = SceneKernelTextBoxEdge.capalphabetic.rawValue
          let cut =
            gapMeasure(runs, p, height: opened(line)).height
            - gapMeasure(runs, p, height: line).height
          check(abs(cut - between) < 0.01, "line room between the trimmed edges of \(name): \(cut)")
        }
      }
    }

    let font = gapFont(8, 28)
    for line: Float? in [nil, 40] {
      func heights(_ height: Float?) -> (measured: Float, drawn: Float) {
        let area = UITextView()
        (area.font, area.text, area.textContainerInset) = (font, "H\nH\nH", .zero)
        area.textContainer.lineFragmentPadding = 0
        let own = height.map { CGFloat($0) } ?? normalLineHeight(font)
        applyEditorLineMetrics(area, font, own, 0)
        let size = CGSize(width: 80, height: CGFloat.greatestFiniteMagnitude)
        var p = ExactSceneMeasureParagraph()
        (p.field, p.whitespace) = (2, SceneKernelWhiteSpace.prewrap.rawValue)
        let measured = gapMeasure([GapRun(text: "H\nH\nH", size: 28)], p, height: height)
        return (measured.height, Float(area.sizeThatFits(size).height))
      }
      let (closed, open) = (heights(line), heights(opened(line)))
      check(
        abs(open.measured - closed.measured - 2 * room) < 0.01
          && abs(open.drawn - closed.drawn - 2 * room) < 0.01,
        "text area with room on \(line ?? 0): \(open), without it \(closed)")
    }
  }
}
