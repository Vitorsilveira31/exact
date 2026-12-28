import UIKit
import WebKit

#if APPEARANCE && DEVELOPMENT
  extension SessionView {
    func observePaintCommit() {
      guard argument("--navigation-walk") != nil,
        let colour = navigation.values.first?.topViewController?.view.backgroundColor
      else { return }
      operationWork["mounted-backing"] = Int(colour.cgColor.alpha)
    }
  }
#endif

// Simulator acceptance calls the handlers below URL delivery and touch dispatch.
extension FrameObserver {
  @MainActor func navigationWalk(_ controller: ScreenController) -> Bool {
    guard let file = argument("--navigation-walk"), let name = argument("--tree"),
      let h = controller.sessions.first
    else { return false }
    do {
      let bytes = try Data(contentsOf: Bundle.main.bundleURL.appendingPathComponent(file))
      guard let steps = try JSONSerialization.jsonObject(with: bytes) as? [[String: String]] else {
        throw NSError(domain: "navigation walk needs steps with string values", code: 1)
      }
      // A full-screen presentation can detach its presenter from the window.
      guard let window = h.window ?? h.modals.presentedWindow
      else { return true }
      #if REPORTS
        if walk.isEmpty, steps.contains(where: { $0["rotate"] != nil }),
          h.viewport.width > h.viewport.height
        {
          guard CACurrentMediaTime() - walkStart < 5, let scene = window.windowScene else {
            throw NSError(domain: "walk never presented a portrait viewport", code: 1)
          }
          if scene.interfaceOrientation != .portrait {
            scene.requestGeometryUpdate(.iOS(interfaceOrientations: .portrait))
          }
          return true
        }
      #endif
      lazy var nav = h.navigation.values.first {
        $0.viewIfLoaded?.window === window && !$0.view.isHidden
      }
      let pageID = steps.first?["wait-for-page"]
      let hostedPage = pageID.flatMap { id in
        h.views.first { h.testIdentifier($0.key) == id }?.value.subviews.first as? WKWebView
      }
      lazy var port = nav?.topViewController?.contentScrollView(for: .top)
      lazy var scroll =
        hostedPage?.scrollView ?? port
        ?? h.views.values.lazy.compactMap { $0 as? UIScrollView }.first
      // A drag runs while XCTest holds the checkpoint. A tap runs after its release.
      let awaitingDrag = walk.count > walkNext && steps[walkNext]["sheet-drag"] != nil
      let samplingTap =
        walk.count == walkNext && walkNext > 0
        && steps[walkNext - 1]["sample-sheet-resize"] != nil
      if awaitingDrag || samplingTap,
        let nav = controller.presentedViewController as? UINavigationController,
        let owner = nav.topViewController, let page = owner.viewIfLoaded,
        let layer = page.layer.presentation(),
        let scroll = owner.contentScrollView(for: .top), let port = scroll.layer.presentation()
      {
        // The sheet scales in window coordinates. Both edges belong to the moving page.
        let guide = layer.bounds.inset(by: page.safeAreaInsets)
        let frame = port.convert(port.bounds, to: layer)
        sampleSheetMotion(
          layer, window, h, guide, frame,
          scroll: awaitingDrag && steps[walkNext]["in-content"] != nil
            ? port.bounds.minY + scroll.adjustedContentInset.top : nil,
          trackPage: awaitingDrag && steps[walkNext]["page-drag"] != nil)
      }
      if walk.count > walkNext {
        let permit = document("\(name).\(walkNext).advance")
        guard FileManager.default.fileExists(atPath: permit.path) else { return true }
        try FileManager.default.removeItem(at: permit)
        let step = steps[walkNext]
        walkNext += 1
        walkStart = CACurrentMediaTime()
        try drive(step, controller, h, window)
        if let name = step["press-bar"] { try pressBarItem(name, nav) }
        moveWalkScroll(step, scroll, h)
        // The collapsed bar's inset stops short of the expanded top.
        if step["page-top"] != nil, walk.count > 1, let top = walk[1]["pageTop"] as? CGFloat {
          hostedPage?.scrollView.contentOffset.y = top
        }
        if let id = step["check-safe-frame"] {
          let checkpoint = walkNext - 1
          var positions: [[[Double]]] = []
          var presenters: [[String: Any]] = []
          func sample() {
            // A display tick can record the checkpoint before UIKit commits its layout.
            let observing = step["check-presenter"] != nil && self.walkNext == checkpoint + 1
            guard self.walk.count == checkpoint + 1 || (observing && self.walk.count <= steps.count)
            else { return }
            afterFrameCommit(sample)
            let view = h.views.first { h.testIdentifier($0.key) == id }?.value
            guard let v = view, v.window === window,
              let page = h.hostViewController(for: v), let top = page.viewIfLoaded
            else { return }
            let guide = top.safeAreaLayoutGuide.layoutFrame
            let position = [rect(guide), rect(v.convert(v.bounds, to: top))]
            if positions.last != position {
              positions.append(position)
              self.walk[checkpoint]["safeFrames"] = positions
            }
            if let key = step["check-presenter"],
              let p = page.presentingViewController?.viewIfLoaded?.safeAreaInsets
            {
              let label = h.views.first { h.testIdentifier($0.key) == key }?.value as? UILabel
              let text = label?.window === window ? label?.text ?? "" : ""
              let edges = [p.top, p.right, p.bottom, p.left]
              if presenters.last?["insets"] as? [CGFloat] != edges
                || presenters.last?["text"] as? String != text
              {
                presenters.append(["insets": edges, "text": text])
                self.walk[checkpoint]["presenterFrames"] = presenters
              }
            }
          }
          afterFrameCommit(sample)
        }
        ticks = 0
        return true
      }
      if walkNext > 0, let sample = steps[walkNext - 1]["sample-handoff"] {
        let marker = document("\(name).\(walkNext).handoff")
        let permit = document("\(name).\(walkNext).resume")
        if !FileManager.default.fileExists(atPath: marker.path), let session = h.session {
          let url = stringBytes { exact_session_url(session, $0) }
          if sample == "covered" { holdPaint(in: window, until: permit) }
          let layer = window.layer
          let now = layer.convertTime(CACurrentMediaTime(), from: nil)
          layer.speed = 0
          layer.timeOffset = now
          CATransaction.flush()
          try JSONSerialization.data(withJSONObject: ["url": url]).write(
            to: marker, options: .atomic)
          return true
        }
        guard FileManager.default.fileExists(atPath: permit.path) else { return true }
        if window.layer.speed == 0 {
          let held = window.layer.timeOffset
          window.layer.speed = 1
          window.layer.timeOffset = 0
          window.layer.beginTime = window.layer.convertTime(CACurrentMediaTime(), from: nil) - held
        }
      }
      // The URL can change before UIKit mounts the destination and starts its transition.
      if walkNext > 0, let label = steps[walkNext - 1]["wait-for-label"],
        !h.views.values.contains(where: { $0.window === window && $0.accessibilityLabel == label })
      {
        if CACurrentMediaTime() - walkStart < 5 { return true }
        throw NSError(domain: "walk label did not appear: \(label)", code: 1)
      }
      // During a change of presenter the control can be mounted behind a dimming view.
      if walkNext > 0, let label = steps[walkNext - 1]["wait-for-control"] {
        let ready = h.views.values.contains { view in
          guard view is UIControl, view.window === window, view.accessibilityLabel == label else {
            return false
          }
          let frame = view.convert(view.bounds, to: window)
          return window.hitTest(CGPoint(x: frame.midX, y: frame.midY), with: nil) === view
        }
        if !ready {
          if CACurrentMediaTime() - walkStart < 8 { return true }
          throw NSError(domain: "walk control did not receive hits: \(label)", code: 1)
        }
      }
      // WebKit can finish loading before it publishes the document height.
      if walkNext == 1, let pageID {
        guard let page = hostedPage, !page.isLoading,
          page.scrollView.contentSize.height > page.bounds.height, port === page.scrollView
        else {
          if CACurrentMediaTime() - walkStart < 10 { return true }
          throw NSError(domain: "page did not become the active scroller: \(pageID)", code: 1)
        }
      }
      // Drive the next operation only after UIKit hands control back to the new top.
      if walkNext > 0, CACurrentMediaTime() - walkStart < 3,
        h.navigation.values.contains(where: { $0.transitionCoordinator?.isAnimated == true })
          || (controller.presentedViewController as? UINavigationController)?
            .transitionCoordinator?.isAnimated == true
      {
        return true
      }
      if steps.contains(where: { $0["focus"] != nil }) {
        if walkKeyboard == nil { walkKeyboard = WalkKeyboard() }
        if walk.count > 0 && CACurrentMediaTime() - walkStart < 0.5 { return true }
        if walk.count > 0 && steps[walk.count - 1]["focus"] != nil,
          walkKeyboard?.shows == 0 && CACurrentMediaTime() - walkStart < 4
        {
          return true
        }
      }
      if walk.count > 0
        && (steps[walk.count - 1]["retire"] != nil || steps[walk.count - 1]["fill"] != nil
          || steps[walk.count - 1]["animated-edits"] != nil
          || steps[walk.count - 1]["reopen-sheet"] != nil)
        && CACurrentMediaTime() - walkStart < 1.5
      {
        return true
      }
      if walk.count > 0 && steps[walk.count - 1]["back"] != nil
        && CACurrentMediaTime() - walkStart < 0.6
      {
        return true
      }
      if walk.count > 0 && steps[walk.count - 1]["wait-for-clock"] != nil
        && CACurrentMediaTime() - walkStart < 0.65
      {
        return true
      }
      if walk.count > 0, isTurning(window, steps[walk.count - 1]) { return true }
      #if CLOCK
        if walkNext > 0, steps[walkNext - 1]["observe-wake-pair"] != nil,
          let before = walk[walkNext - 1]["clockWakes"] as? Int
        {
          let checkpoint = walkNext - 1
          let wakes = h.wake.wakes - before
          if wakes == 1 && walk[checkpoint]["quietWakeRevision"] == nil,
            let snapshot = h.snapshot
          {
            walk[checkpoint]["quietWakeRevision"] = snapshot.header.revision
            walk[checkpoint]["quietWakeMilliseconds"] = (CACurrentMediaTime() - walkStart) * 1000
          }
          if (wakes < 2 || h.acknowledgement != nil) && CACurrentMediaTime() - walkStart < 4 {
            return true
          }
        }
      #endif
      #if REPORTS
        if walk.count > 0, steps[walk.count - 1]["scroll-batch"] != nil {
          let checkpoint = walk.count - 1
          let before = walk[checkpoint]["postedBefore"] as! Int
          walk[checkpoint]["batchSent"] = h.reports.posted - before
          walk[checkpoint]["batchRemaining"] = h.views.values.filter { $0 is UIScrollView }.count
        }
        if walk.count > 0, steps[walk.count - 1]["scroll-identity"] != nil {
          if h.acknowledgement != nil { return true }
          let checkpoint = walk.count - 1
          let before = walk[checkpoint]["postedBefore"] as! Int
          walk[checkpoint]["identitySent"] = h.reports.posted - before
          walk[checkpoint]["retainedReports"] = h.reports.pending.count
          #if DEVELOPMENT
            let previous = walk[checkpoint]["turnsBefore"] as! Int
            walk[checkpoint]["identityTurns"] = Array(try turns(h).dropFirst(previous))
          #endif
        }
        if walk.count > 0, steps[walk.count - 1]["rotate"] != nil {
          let checkpoint = walk.count - 1
          if let report = walk[checkpoint]["rotationReport"] as? [String: Any] {
            if try !finishRotationReport(h, checkpoint, report) { return true }
          } else {
            if let error = walk[checkpoint]["rotationError"] as? String {
              throw NSError(domain: error, code: 1)
            }
            if h.viewport.width <= h.viewport.height || h.acknowledgement != nil {
              guard CACurrentMediaTime() - walkStart < 5 else {
                throw NSError(domain: "walk never presented a landscape viewport", code: 1)
              }
              return true
            }
            try startRotationReport(h, checkpoint)
            return true
          }
        }
      #endif
      #if ALERTS
        if h.dialogues.moving || controller.presentedViewController?.isBeingDismissed == true {
          return true
        }
      #endif
      #if NAV_POP_ACCEPTANCE
        if walkNext > 0, var pop = walk[walk.count - 1]["retiredPop"] as? [String: Any] {
          pop["turns"] = try turns(h).count - (pop["turnsBefore"] as! Int)
          pop["publications"] = h.snapshot!.header.revision - (pop["revisionBefore"] as! UInt64)
          pop["url"] = h.session.map { session in stringBytes { exact_session_url(session, $0) } }
          walk[walk.count - 1]["retiredPop"] = pop
        }
      #endif
      #if NATIVE_CALLBACK_ACCEPTANCE || NAV_POP_ACCEPTANCE
        if walkNext > 0 {
          let checkpoint = walk.count - 1
          if let before = walk[checkpoint].removeValue(forKey: "nativeTurnsBefore") as? Int {
            walk[checkpoint]["nativeTurns"] = Array(try turns(h).dropFirst(before))
          }
        }
      #endif
      #if NATIVE_CALLBACK_ACCEPTANCE
        if walkNext > 0, steps[walkNext - 1]["native-request-ui"] != nil {
          let checkpoint = walk.count - 1
          if var request = walk[checkpoint]["nativeRequest"] as? [String: Any] {
            request["turns"] = try turns(h).count - (request["turnsBefore"] as! Int)
            request["publications"] =
              h.snapshot!.header.revision - (request["revisionBefore"] as! UInt64)
            request["pending"] = h.dialogues.pending != nil
            request["presented"] =
              h.dialogues.controllers[request["node"] as! UInt32]?.presentingViewController != nil
            walk[checkpoint]["nativeRequest"] = request
          }
        }
      #endif
      let labels = h.views.compactMap { id, v -> [String: Any]? in
        guard v is UILabel || v is UIButton else { return nil }
        let btn = v as? UIButton
        let text = (v as? UILabel)?.text ?? btn?.configuration?.title ?? btn?.currentTitle ?? ""
        let frame = v.convert(v.bounds, to: window).intersection(window.bounds)
        var at: UIView? = v
        var shown = v.window === window && !frame.isNull && !frame.isEmpty
        while let a = at {
          shown = shown && !a.isHidden && a.alpha > 0.01
          at = a.superview
        }
        return [
          "testId": h.testIdentifier(id) ?? "",
          "node": id, "text": text, "frame": rect(frame.isNull ? .zero : frame),
          "shown": shown, "selected": v.accessibilityTraits.contains(.selected),
        ]
      }
      var reading: [String: Any] = [
        "gestureEdges": controller.preferredScreenEdgesDeferringSystemGestures.rawValue,
        "statusStyle": controller.preferredStatusBarStyle.rawValue,
        "barsHidden": controller.prefersStatusBarHidden,
        "milliseconds": (CACurrentMediaTime() - walkStart) * 1000,
      ]
      reading["labels"] = labels
      reading["refusal"] = h.failure?.text ?? ""
      let sheets = Array(
        sequence(first: controller as UIViewController) { $0.presentedViewController }.dropFirst())
      if let sheet = sheets.last {
        if let p = sheet.presentingViewController?.viewIfLoaded?.safeAreaInsets {
          reading["presenterInsets"] = [p.top, p.right, p.bottom, p.left]
        }
        reading["presenterDetached"] = h.window == nil
        reading["sheetDarkContent"] = sheet.preferredStatusBarStyle == .darkContent
        reading["sheetEdges"] = sheet.preferredScreenEdgesDeferringSystemGestures.rawValue
        reading["sheetHomeHidden"] = sheet.prefersHomeIndicatorAutoHidden
        reading["sheetBarsHidden"] = sheet.prefersStatusBarHidden
        if let stack = sheet as? UINavigationController,
          let page = stack.topViewController?.viewIfLoaded
        {
          if let presentation = stack.sheetPresentationController {
            reading["undimmed"] = presentation.largestUndimmedDetentIdentifier?.rawValue
            if #available(iOS 27.0, *) {
              reading["trailingSheet"] = presentation.preferredPlacement == .trailing
            }
            reading["firstStop"] = presentation.detents.first?.identifier.rawValue
            reading["largeFirst"] = presentation.detents.first?.identifier == .large
            reading["stop"] = presentation.selectedDetentIdentifier?.rawValue
            // UIKit makes one container for each presentation. A freed address can come back.
            if let container = presentation.containerView?.layer {
              let mark = container.value(forKey: "walkFirstSeen") ?? CACurrentMediaTime()
              container.setValue(mark, forKey: "walkFirstSeen")
              reading["sheetPresentation"] = mark
            }
            reading["stopCount"] = presentation.detents.count
            reading["hasGrabber"] = presentation.prefersGrabberVisible
            reading["edgeAttached"] = presentation.prefersEdgeAttachedInCompactHeight
            reading["scrollExpands"] = presentation.prefersScrollingExpandsWhenScrolledToEdge
            reading["widthFollows"] = presentation.widthFollowsPreferredContentSizeWhenEdgeAttached
          }
          reading["sheetGuide"] = rect(page.safeAreaLayoutGuide.layoutFrame)
          reading["sheetBounds"] = rect(page.bounds)
          reading["sheetIdentity"] = String(describing: ObjectIdentifier(stack))
          reading["sheetVisit"] = h.modalEntryGroups().last?.entries.first?.visit
          reading["sheetFrame"] = rect(page.convert(page.bounds, to: window))
          reading["windowBounds"] = rect(window.bounds)
          reading["windowGuide"] = rect(window.safeAreaLayoutGuide.layoutFrame)
          reading["compactHeight"] = window.traitCollection.verticalSizeClass == .compact
          if walkNext > 0, steps[walkNext - 1]["sheet-note"] != nil {
            let root = controller.view!
            reading["windowKeyboard"] = rect(
              root.convert(root.keyboardLayoutGuide.layoutFrame, to: window))
          }
          reading["windowBottom"] = window.safeAreaInsets.bottom
          reading["sheetBottom"] = page.safeAreaInsets.bottom
          reading["formSheet"] = stack.modalPresentationStyle == .formSheet
          reading["fullScreen"] = stack.modalPresentationStyle == .fullScreen
          if let entry = h.snapshot?.entries.first(where: { $0.modal_group != 0 }) {
            reading["modalVisit"] = entry.visit
            reading["projectedFullscreen"] =
              entry.presentation == ScenePresentation.fullscreen.rawValue
          }
          reading["pageSheet"] = stack.modalPresentationStyle == .pageSheet
          reading["sheetContentFrame"] = rect(
            page.convert(page.safeAreaLayoutGuide.layoutFrame, to: window))
          if let port = stack.topViewController?.contentScrollView(for: .top) {
            reading["sheetScrollFrame"] = rect(port.convert(port.bounds, to: window))
            reading["sheetScrollY"] = port.contentOffset.y + port.adjustedContentInset.top
          }
        }
      }
      reading["url"] = h.session.map { session in stringBytes { exact_session_url(session, $0) } }
      #if CLOCK
        if steps.contains(where: { $0["observe-wake-pair"] != nil }), let snapshot = h.snapshot {
          reading["clockWakes"] = h.wake.wakes
          reading["clockRevision"] = snapshot.header.revision
        }
      #endif
      if argument("--viewport-cover-work") != nil { reading["outlets"] = h.navigation.count }
      #if ALERTS
        reading["modal"] = controller.presentedViewController != nil
        reading["alert"] = controller.presentedViewController is UIAlertController
        reading["modalDepth"] = sheets.count
        if let id = walk.last?["reopenNode"] as? UInt32, let sheet = sheets.last {
          walk[walk.count - 1]["reopened"] =
            h.dialogues.controllers[id] === sheet && sheet.viewIfLoaded?.window === window
        }
        if walk.count > 0, steps[walk.count - 1]["dismiss-sheet"] != nil {
          reading["dismissalPending"] = h.dialogues.pending != nil
        }
        if let snapshot = h.snapshot {
          reading["dialogCoverage"] = snapshot.all.compactMap { id -> [String: Any]? in
            guard let _: ExactSceneDialog = snapshot.row(id, .dialog) else { return nil }
            return [
              "node": id, "parent": snapshot.parent(id), "inert": snapshot.inert(id),
              "controller": h.dialogues.controllers[id] != nil,
            ]
          }
        }
      #endif
      if let nav, let parent = nav.view.superview, let top = nav.topViewController?.view {
        if let page = nav.topViewController { reading["barPolicy"] = barPolicy(page) }
        if let page = hostedPage, page.window === window {
          reading["pageTop"] = -page.scrollView.adjustedContentInset.top
          reading["pageScroll"] = String(describing: ObjectIdentifier(page.scrollView))
          reading["followsPage"] = port === page.scrollView
        }
        if let port {
          let adjusted = port.adjustedContentInset
          let track = port.verticalScrollIndicatorInsets
          reading["contentScroll"] = [
            "frame": rect(port.convert(port.bounds, to: window)),
            "mode": port.contentInsetAdjustmentBehavior.rawValue,
            "adjusted": [adjusted.top, adjusted.bottom],
            "offset": port.contentOffset.y,
            "automatic": port.automaticallyAdjustsScrollIndicatorInsets,
            "vertical": [track.top, track.bottom],
          ]
        }
        let presented = controller.presentedViewController?.view
        reading["stack"] = [
          "parent": String(describing: type(of: parent)),
          "frame": rect(top.convert(top.bounds, to: window)),
          "bar": rect(nav.navigationBar.convert(nav.navigationBar.bounds, to: window)),
          "barHidden": nav.isNavigationBarHidden,
          "guide": rect(top.safeAreaLayoutGuide.layoutFrame),
          "contentFrame": rect(top.convert(top.safeAreaLayoutGuide.layoutFrame, to: window)),
          "navigationFrame": rect(nav.view.convert(nav.view.bounds, to: window)),
          "backing": top.backgroundColor?.resolvedColor(with: top.traitCollection).cgColor.alpha
            ?? -1,
          "entryBackings": nav.viewControllers.map { $0.view.backgroundColor?.cgColor.alpha ?? -1 },
          "opaque": nav.view.isOpaque,
          "insidePresentedController": presented.map { nav.view.isDescendant(of: $0) } ?? false,
          "ownedByPresentedController": nav.parent != nil && nav.parent === sheets.first,
        ]
      }
      reading["scroll"] = scroll.map { rect($0.convert($0.bounds, to: window)) }
      try readWalkFields(h, window, steps, into: &reading)
      if steps.first?["check-sheet-access"] != nil {
        reading["access"] = walkSheetAccess(h, sheets.last)
      }
      reading["hits"] = Dictionary(
        h.views.values.compactMap { view -> (String, String)? in
          guard let c = view as? UIControl, let name = c.accessibilityLabel, c.window === window
          else { return nil }
          let r = c.convert(c.bounds, to: window)
          var hit = window.hitTest(CGPoint(x: r.midX, y: r.midY), with: nil)
          while let view = hit, !(view is UIControl) { hit = view.superview }
          return (name, hit?.accessibilityLabel ?? "")
        }, uniquingKeysWith: { first, _ in first })
      #if DEVELOPMENT
        if walkNext > 0,
          let size = steps[walkNext - 1]["measure-viewport-outlets"].flatMap(Int.init)
        {
          reading["viewport-work"] = try measureViewportWork(h, size)
        }
        reading["work"] = h.operationWork
        h.operationWork = [:]
      #endif
      #if TABS_ACCEPTANCE
        reading["queries"] = Dictionary(
          uniqueKeysWithValues: h.views.compactMap { id, view -> (String, [String])? in
            guard let label = view as? UILabel,
              ["first", "second", "detail"].contains(label.text ?? "")
            else { return nil }
            return (label.text!, (try? h.observedTexts(id)) ?? [])
          })
      #endif
      if walk.isEmpty && CommandLine.arguments.contains("--paint-references") {
        reading["paintReferences"] = installPaintReferences(in: window)
      }
      if argument("--delay-paint-at").flatMap(Int.init) == walkNext {
        holdPaint(in: window, until: document("\(name).\(walkNext).paint-ready"))
      }
      walk.append(reading)
      if walkNext < steps.count {
        write("\(name).\(walkNext)", controller)
        return true
      }
      return false
    } catch {
      h.refuse("navigation walk: \(error)")
      walk.append(["labels": [], "refusal": h.failure?.text ?? String(describing: error)])
      write("\(name).\(walkNext)", controller)
      return false
    }
  }

  #if DEVELOPMENT
    private func measureViewportWork(_ host: SessionView, _ size: Int) throws -> [String: Any] {
      guard let snapshot = host.snapshot, size == 1 || size == 8 else {
        throw NSError(
          domain: "viewport work needs a presented snapshot and 1 or 8 outlets", code: 1)
      }
      let entryNodes = Set(snapshot.entries.map(\.node))
      let outlets = snapshot.all.filter { !entryNodes.contains($0) }.prefix(size)
      guard outlets.count == size else {
        throw NSError(domain: "viewport work has fewer than \(size) placed nodes", code: 1)
      }
      let navigation = host.navigation
      let work = host.operationWork
      #if ROUTED_PAINT
        let ancestors = host.navigationAncestors
      #endif
      host.navigation = Dictionary(
        uniqueKeysWithValues: outlets.map {
          ($0, UINavigationController(rootViewController: UIViewController()))
        })
      defer {
        for controller in host.navigation.values { controller.view.removeFromSuperview() }
        host.navigation = navigation
        #if ROUTED_PAINT
          host.navigationAncestors = ancestors
        #endif
        host.layoutEntries()
        host.operationWork = work
      }
      host.operationWork = [:]
      let start = CACurrentMediaTime()
      host.layoutEntries()
      return [
        "placed-outlets": host.operationWork["placed-outlets", default: 0],
        "cover-flag-reads": host.operationWork["cover-flag-reads", default: 0],
        "milliseconds": (CACurrentMediaTime() - start) * 1000,
      ]
    }

  #endif
  #if DEVELOPMENT || NATIVE_CALLBACK_ACCEPTANCE || NAV_POP_ACCEPTANCE
    func turns(_ h: SessionView) throws -> [[String: Any]] {
      guard let session = h.session else {
        throw NSError(domain: "walk has no session to inspect", code: 1)
      }
      let bytes = Array(#"{"inspect":true}"#.utf8)
      let response = bytes.withUnsafeBufferPointer { bytes in
        stringBytes { exact_session_drive(session, bytes.baseAddress, bytes.count, $0) }
      }
      let record = try JSONSerialization.jsonObject(with: Data(response.utf8)) as? [String: Any]
      guard let turns = record?["turns"] as? [[String: Any]] else {
        throw NSError(domain: "walk did not read the engine turns", code: 1)
      }
      return turns
    }
  #endif

  #if REPORTS
    func scrollBeforeChange(_ h: SessionView, _ mode: String, _ checkpoint: Int) throws {
      guard let session = h.session, let snapshot = h.snapshot,
        let scroll = h.views.values.compactMap({ $0 as? UIScrollView }).first,
        let node = snapshot.node(scroll.tag), mainAxis(scroll).maximum > 0
      else {
        throw NSError(domain: "walk has no scrollable target", code: 1)
      }
      walk[checkpoint]["postedBefore"] = h.reports.posted
      #if DEVELOPMENT
        walk[checkpoint]["turnsBefore"] = try turns(h).count
      #endif
      let capture = {
        scroll.setContentOffset(CGPoint(x: 0, y: mainAxis(scroll).maximum), animated: false)
      }
      let inFlight = mode == "in-flight"
      if !inFlight { capture() }
      if mode == "replace" {
        guard let delayed = h.reports.pending[node.node] else {
          throw NSError(domain: "missing scroll report before replacement", code: 1)
        }
        h.remove(node.node)
        guard h.reports.pending[node.node] == nil else {
          throw NSError(domain: "removal retained a pending scroll report", code: 1)
        }
        h.update(node.node)
        // Simulate an already captured callback arriving after retirement.
        h.reports.pending[node.node] = delayed
        guard let replacement = h.views[node.node] as? UIScrollView, replacement !== scroll else {
          throw NSError(domain: "walk did not replace the scroller under its node", code: 1)
        }
        // Keep the old view alive through the flush so the identity check, not deallocation, drops it.
        DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(250)) {
          withExtendedLifetime(scroll) {}
        }
      } else {
        guard
          exact_session_resize(
            session, Float(h.viewport.width - 1), Float(h.viewport.height), h.font)
        else {
          throw NSError(domain: h.sessionError(), code: 1)
        }
        h.take()
        guard h.views[node.node] === scroll,
          h.snapshot?.node(node.node)?.generation == node.generation
        else {
          throw NSError(domain: "walk resize replaced the scroller", code: 1)
        }
      }
      if inFlight {
        guard h.acknowledgement != nil else {
          throw NSError(
            domain: "walk did not leave a publication awaiting acknowledgement", code: 1)
        }
        capture()
      }
      walk[checkpoint]["pendingAck"] = h.acknowledgement != nil
      guard let captured = h.reports.pending[node.node] else {
        throw NSError(domain: "UIKit did not capture the scroll report", code: 1)
      }
      if mode == "retired" {
        h.reports.pending[node.node] = nil
        let replay = CFRunLoopObserverCreateWithHandler(
          nil, CFRunLoopActivity.beforeWaiting.rawValue, false, CFIndex.max
        ) { [weak self, weak h] _, _ in
          guard let h, h.acknowledgement == nil else { return }
          self?.walk[checkpoint]["afterAck"] = true
          h.reports.pending[node.node] = captured
          h.flushReports()
        }
        CFRunLoopAddObserver(CFRunLoopGetMain(), replay, .commonModes)
      }
      walk[checkpoint]["scrollRevision"] = captured.target.revision
      walk[checkpoint]["scrollSession"] = captured.session
      walk[checkpoint]["scrollNode"] = captured.target.node
      walk[checkpoint]["scrollGeneration"] = captured.target.generation
      walk[checkpoint]["laterRevision"] = h.snapshot?.header.revision
      #if DEVELOPMENT
        if inFlight && h.seeded("rotation-cancels-scroll-observer") {
          h.reports.cancel()
        }
      #endif
    }

    private func startRotationReport(_ h: SessionView, _ checkpoint: Int) throws {
      guard let scroll = h.views.values.compactMap({ $0 as? UIScrollView }).first,
        let snapshot = h.snapshot, let port = snapshot.node(scroll.tag),
        let edges = h.views.values.compactMap({ ($0 as? UILabel)?.text })
          .first(where: { $0.hasPrefix("Edges: ") })
      else {
        throw NSError(
          domain: "walk needs a published scroller and edge count after rotation", code: 1)
      }
      let axis = mainAxis(scroll)
      var report: [String: Any] = [
        "postedBefore": h.reports.posted,
        "edgesBefore": edges,
        "revision": snapshot.header.revision,
        "session": snapshot.header.session,
        "node": port.node,
        "generation": port.generation,
        "viewport": [h.viewport.width, h.viewport.height],
        "port": [port.width, port.height],
        "scrollBounds": [scroll.bounds.width, scroll.bounds.height],
        "maximum": axis.maximum,
      ]
      #if DEVELOPMENT
        report["turnsBefore"] = try turns(h).count
        #if FIELD
          report["takesBefore"] = h.operationWork["publication-attempt", default: 0]
        #endif
      #endif
      let insets = scroll.adjustedContentInset
      let offset =
        axis.across
        ? CGPoint(x: axis.maximum - insets.left, y: scroll.contentOffset.y)
        : CGPoint(x: scroll.contentOffset.x, y: axis.maximum - insets.top)
      report["started"] = CACurrentMediaTime()
      scroll.setContentOffset(offset, animated: false)
      guard let captured = h.reports.pending[port.node] else {
        throw NSError(domain: "UIKit did not capture the landscape scroll", code: 1)
      }
      report["callbackRevision"] = captured.target.revision
      report["offset"] = mainAxis(scroll).offset
      #if DEVELOPMENT
        if h.seeded("portrait-scroll-target") {
          var target = captured.target
          target.revision = walk[checkpoint]["portraitRevision"] as! UInt64
          h.reports.pending[port.node] = ScrollReport(
            view: scroll, session: captured.session,
            publicationGeneration: captured.publicationGeneration,
            target: target, offset: captured.offset, maximum: captured.maximum,
            interactive: captured.interactive, completed: captured.completed)
        }
        if h.seeded("rotation-cancels-scroll-observer"), let observer = h.reports.observer {
          CFRunLoopObserverInvalidate(observer)
        }
      #endif
      walk[checkpoint]["rotationReport"] = report
      // Sample after the report observer's take and before the queued acknowledgement follow-up.
      let witness = CFRunLoopObserverCreateWithHandler(
        nil, CFRunLoopActivity.beforeWaiting.rawValue, false, CFIndex.max
      ) {
        [weak self, weak h] _, _ in
        guard let h else { return }
        self?.walk[checkpoint]["afterFirstTake"] = h.snapshot?.header.revision
        #if DEVELOPMENT
          if h.seeded("scroll-republishes-after-ack"), let session = h.session {
            _ = exact_session_resize(
              session, Float(h.viewport.width - 1), Float(h.viewport.height), h.font)
          }
        #endif
      }
      CFRunLoopAddObserver(CFRunLoopGetMain(), witness, .commonModes)
    }

    private func finishRotationReport(_ h: SessionView, _ checkpoint: Int, _ started: [String: Any])
      throws -> Bool
    {
      let sent = h.reports.posted - (started["postedBefore"] as! Int)
      let elapsed = CACurrentMediaTime() - (started["started"] as! Double)
      guard sent > 0 else {
        if elapsed >= 4 {
          throw NSError(domain: "walk did not post the scroll before the deadline", code: 1)
        }
        return false
      }
      guard h.acknowledgement == nil,
        let firstTake = walk[checkpoint]["afterFirstTake"] as? UInt64
      else {
        if elapsed >= 4 {
          throw NSError(domain: "walk did not present the scroll before the deadline", code: 1)
        }
        return false
      }
      #if FIELD && DEVELOPMENT
        let takes =
          h.operationWork["publication-attempt", default: 0] - (started["takesBefore"] as! Int)
        if firstTake > (started["revision"] as! UInt64), takes < 2 {
          if elapsed >= 4 {
            throw NSError(domain: "walk did not run the acknowledgement follow-up", code: 1)
          }
          return false
        }
      #endif
      guard let scroll = h.views[started["node"] as! UInt32] as? UIScrollView else {
        throw NSError(domain: "walk lost the scroller after posting its offset", code: 1)
      }
      var report = started
      report["sent"] = sent
      report["after"] = h.snapshot?.header.revision
      report["settledOffset"] = mainAxis(scroll).offset
      report["milliseconds"] = elapsed * 1000
      #if VECTORS
        report["vectors"] =
          h.views.values.compactMap { $0 as? SceneVectorView }
          .filter { $0.window != nil && !$0.isHidden && $0.vector != nil }.count
      #else
        report["vectors"] = 0
      #endif
      #if DEVELOPMENT
        walk[checkpoint]["rotationTurns"] = Array(
          try turns(h).dropFirst(started["turnsBefore"] as! Int))
        #if FIELD
          report["takes"] = takes
        #endif
      #endif
      walk[checkpoint]["rotationReport"] = report
      return true
    }
  #endif

  private func holdPaint(in window: UIWindow, until permit: URL) {
    let cover = CALayer()
    cover.frame = window.bounds
    cover.backgroundColor = UIColor.magenta.cgColor
    cover.zPosition = 2
    window.layer.addSublayer(cover)
    _ = Timer.scheduledTimer(withTimeInterval: 0.075, repeats: true) { timer in
      guard FileManager.default.fileExists(atPath: permit.path) else { return }
      cover.removeFromSuperlayer()
      timer.invalidate()
    }
  }

  private func installPaintReferences(in window: UIWindow) -> [[Double]] {
    let points = [CGPoint(x: 16, y: 220), CGPoint(x: 40, y: 220)]
    CATransaction.begin()
    CATransaction.setDisableActions(true)
    defer { CATransaction.commit() }
    for (point, colour) in zip(points, [UIColor.black, .white]) {
      let swatch = CALayer()
      swatch.frame = CGRect(x: point.x - 6, y: point.y - 6, width: 12, height: 12)
      swatch.backgroundColor = colour.cgColor
      swatch.zPosition = 1
      window.layer.addSublayer(swatch)
    }
    if argument("--applier-seed") == "holds-launch-dissolve" {
      let launch = CALayer()
      launch.frame = window.bounds
      launch.backgroundColor =
        UIColor.systemBackground
        .resolvedColor(with: window.traitCollection).cgColor
      launch.opacity = 0.02
      launch.zPosition = 2
      window.layer.addSublayer(launch)
    }
    return points.map { [Double($0.x), Double($0.y)] }
  }
}
