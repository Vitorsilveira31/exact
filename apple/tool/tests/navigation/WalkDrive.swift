import UIKit

extension FrameObserver {
  #if NAV_POP_ACCEPTANCE
    private final class RetiredPop: UINavigationController {
      var original: UINavigationController?
      weak var destination: UIViewController?
      override var topViewController: UIViewController? { destination }
    }

    private var retiredPop: RetiredPop {
      acceptanceObject(RetiredPop.self) { RetiredPop() }
    }

    private func deliverRetiredPop(_ h: SessionView) throws -> [String: Any] {
      guard let retired = retiredPop.original, let snapshot = h.snapshot,
        h.navigation.count == 1, let live = h.navigation.values.first, live !== retired,
        let previous = live.viewControllers.dropLast().last, live.topViewController !== previous
      else {
        throw NSError(
          domain: "the tab switch must retire the outlet and present a previous entry", code: 1)
      }
      let turnsBefore = try turns(h).count
      let start = CACurrentMediaTime()
      let revisionBefore = snapshot.header.revision
      #if DEVELOPMENT
        let postsBefore = h.navigationTrace.count
      #endif
      #if BACK_GUARDS
        // UIKit announces a destination before it reports it shown, and a guarded
        // controller posts Back only for the destination it announced.
        h.navigationController(retired, willShow: previous, animated: true)
      #endif
      h.navigationController(retired, didShow: previous, animated: true)
      if retired.topViewController !== previous {
        // Exercise the outlet check with a matching top without reparenting the live page.
        retiredPop.destination = previous
        h.navigationController(retiredPop, didShow: previous, animated: true)
      }
      var sample: [String: Any] = [
        "turnsBefore": turnsBefore, "revisionBefore": revisionBefore,
        "milliseconds": (CACurrentMediaTime() - start) * 1000,
      ]
      #if DEVELOPMENT
        sample["posts"] = h.navigationTrace.count - postsBefore
      #endif
      return sample
    }
  #endif

  func drive(
    _ step: [String: String], _ controller: ScreenController, _ h: SessionView, _ window: UIWindow
  ) throws {
    changeCaptureTop(step, h)
    let outer = controller.presentedViewController
    if let extra = step["outer-insets"].flatMap(Double.init) {
      outer?.additionalSafeAreaInsets = .init(top: extra, left: 0, bottom: 2 * extra, right: 0)
    } else if step["sheet-large"] != nil {
      outer?.sheetPresentationController?.selectedDetentIdentifier = .large
    }
    #if NAV_POP_ACCEPTANCE
      if step["remember-navigation"] != nil {
        guard h.navigation.count == 1, let nav = h.navigation.values.first,
          nav.viewControllers.count == 2
        else {
          throw NSError(domain: "retired pop needs one outlet with a previous entry", code: 1)
        }
        retiredPop.original = nav
      }
      if step["retired-pop"] != nil {
        walk[walk.count - 1]["retiredPop"] = try deliverRetiredPop(h)
      }
    #endif
    #if NATIVE_CALLBACK_ACCEPTANCE || NAV_POP_ACCEPTANCE
      if step["record-native-turns"] != nil {
        walk[walk.count - 1]["nativeTurnsBefore"] = try turns(h).count
      }
    #endif
    #if NATIVE_CALLBACK_ACCEPTANCE
      if let step = step["native-request-setup"] { try prepareNativeRequest(h, step) }
      if let name = step["native-capture"] {
        let fixture = try NativeCallbackFixture.named(name)
        let previous = try fixture.target(h)
        let retired = SessionView(
          frame: h.frame, identity: h.identity, openAtCreation: name != "back")
        defer { retired.dispose() }
        if name == "back" { retired.open("/detail") } else { retired.take() }
        nativeCallbackCapture = (previous, try fixture.target(retired))
      }
      if let name = step["native-callback"] {
        guard let capture = nativeCallbackCapture else {
          throw NSError(domain: "native callback comparison needs a captured publication", code: 1)
        }
        walk[walk.count - 1]["nativeCallbacks"] = try checkNativeCallback(
          h, name, capture.shown, capture.retired)
      }
      if let mode = step["native-request-ui"], let capture = nativeCallbackCapture {
        walk[walk.count - 1]["nativeRequest"] = try startNativeRequest(h, capture.shown, mode: mode)
      }
      if step["native-abort"] != nil {
        walk[walk.count - 1]["nativeAbort"] = try checkNativeAbort(h)
      }
      if let name = step["alert-action"] {
        guard let snapshot = h.snapshot,
          let id = snapshot.all.first(where: { snapshot.name($0) == name })
        else {
          throw NSError(domain: "walk alert action absent: \(name)", code: 1)
        }
        walk[walk.count - 1]["nativeTurnsBefore"] = try turns(h).count
        let checkpoint = walk.count - 1
        let deliver: AlertDelivery?
        if let count = step["alert-queue-fill"].flatMap(Int.init) {
          deliver = { target, close in
            self.walk[checkpoint]["alertQueueFill"] = self.fillAlertQueue(h, count: count)
            let queued = h.dialogues.deliverAlert(target, then: close)
            self.walk[checkpoint]["alertActivateQueued"] = queued
            self.walk[checkpoint]["alertPostError"] = h.failure?.text ?? ""
            return queued
          }
        } else if step["alert-replace-action"] != nil {
          deliver = { target, close in
            let step = self.replaceAlertAction(h, target: target, close: close)
            self.walk[checkpoint]["alertReplacement"] = step
            return step["activateQueued"] as? Bool == true
          }
        } else {
          deliver =
            h.seeded("alert-skips-close")
            ? { target, _ in h.nativeInput(target, .activate) } : nil
        }
        guard try h.dialogues.press(id, deliver: deliver) else {
          throw NSError(domain: "walk alert action was not presented: \(name)", code: 1)
        }
      }
    #endif
    if let url = step["open"] { controller.open(url) }
    if step["back"] != nil {
      guard let nav = h.navigation.values.first, let entering = nav.viewControllers.dropLast().last
      else {
        throw NSError(domain: "walk Back requires two entries", code: 1)
      }
      walk[walk.count - 1]["enteringBacking"] = entering.view.backgroundColor?.cgColor.alpha ?? -1
      nav.popViewController(animated: true)
    }
    if let style = step["appearance"] {
      window.overrideUserInterfaceStyle = style == "dark" ? .dark : .light
    }
    #if REPORTS
      if let batch = step["scroll-batch"] {
        let scrolls = h.views.values.compactMap { $0 as? UIScrollView }.sorted { $0.tag < $1.tag }
        guard scrolls.count == 2, scrolls.allSatisfy({ mainAxis($0).maximum > 0 }) else {
          throw NSError(domain: "walk needs two scrollable lists", code: 1)
        }
        walk[walk.count - 1]["postedBefore"] = h.reports.posted
        var reporting = scrolls[...]
        if batch == "queued" {
          let controls = h.views.values.compactMap { $0 as? UIControl }
          guard let button = controls.first(where: { $0.accessibilityLabel == "Remove" }),
            let snapshot = h.snapshot, let node = snapshot.node(button.tag), let session = h.session
          else {
            throw NSError(domain: "walk needs the presented Remove action", code: 1)
          }
          var target = ExactSceneTarget(
            revision: snapshot.header.revision, node: node.node, generation: node.generation)
          #if CAPTURED_SHOWN
            guard let shown = snapshot.shown(target) else {
              throw NSError(domain: "missing shown identity", code: 1)
            }
            var queued = false
            guard exact_session_press(session, &target, shown.authority.raw, &queued), queued
            else { throw NSError(domain: h.sessionError(), code: 1) }
          #elseif !CAPTURED_SESSION
            guard exact_session_press(session, &target) else {
              throw NSError(domain: h.sessionError(), code: 1)
            }
          #else
            throw NSError(domain: "this product has no shown press receiver", code: 1)
          #endif
          reporting = reporting.dropFirst()
        }
        for scroll in reporting {
          scroll.setContentOffset(CGPoint(x: 0, y: mainAxis(scroll).maximum), animated: false)
        }
      }
      if let identity = step["scroll-identity"] {
        try scrollBeforeChange(h, identity, walk.count - 1)
      }
      if step["rotate"] != nil {
        guard let scene = window.windowScene else {
          throw NSError(domain: "walk cannot rotate without a window scene", code: 1)
        }
        let checkpoint = walk.count - 1
        walk[checkpoint]["portraitViewport"] = [h.viewport.width, h.viewport.height]
        walk[checkpoint]["portraitRevision"] = h.snapshot?.header.revision
        scene.requestGeometryUpdate(.iOS(interfaceOrientations: .landscapeRight)) { error in
          self.walk[checkpoint]["rotationError"] = error.localizedDescription
        }
      }
    #endif
    #if DEVELOPMENT && FIELD_CHANGE && CAPTURED_SHOWN
      if step["drop-draft-capture"] != nil {
        guard let field = editField(h), field.isFirstResponder,
          let draft = h.changeDrafts.removeValue(forKey: UInt32(clamping: field.tag)),
          let shown = draft.owner, let text = field.text,
          h.deliverText(shown, text, capture: FieldCapture())
        else { throw NSError(domain: "the seed needs one held draft to post", code: 1) }
      }
      if step["resample-held-capture"] != nil {
        guard let field = editField(h), field.isSecureTextEntry else {
          throw NSError(domain: "the Return seed needs a secure editor", code: 1)
        }
        let id = UInt32(clamping: field.tag)
        guard let draft = h.changeDrafts[id], draft.owner != nil, !draft.capture.isSecure else {
          throw NSError(domain: "the Return seed needs an ordinary draft", code: 1)
        }
        h.changeDrafts[id]?.capture = draft.capture.extending(field)
      }
    #endif
    if let name = step["focus"] {
      guard
        let field = h.views.values.compactMap({ $0 as? UITextField }).first(where: {
          $0.accessibilityLabel == name
        }),
        field.becomeFirstResponder()
      else { throw NSError(domain: "walk cannot focus \(name)", code: 1) }
    }
    #if CLOCK
      if step["wake-before-edit"] != nil { try wakeFieldClock(h, advance: true) }
    #endif
    #if NATIVE_HINTS && CAPTURED_SESSION && !CAPTURED_SHOWN
      if step["fill"].flatMap(Int.init) != nil {
        throw NSError(domain: "queue fill needs a shown native input receiver", code: 1)
      }
    #elseif NATIVE_HINTS
      if let count = step["fill"].flatMap(Int.init) {
        let control =
          h.seeded("field-fills-label")
          ? h.views.values.first { ($0 as? UILabel)?.text == "Fill queue" }
          : h.views.values.first { ($0 as? UIButton)?.accessibilityLabel == "Fill queue" }
        guard let control, let snapshot = h.snapshot, let node = snapshot.node(control.tag),
          let session = h.session
        else {
          throw NSError(domain: "queue fill control is absent", code: 1)
        }
        var target = ExactSceneTarget(
          revision: snapshot.header.revision, node: node.node, generation: node.generation)
        for _ in 0..<count {
          guard postActivation(h, session, &target) else {
            throw NSError(domain: h.sessionError(), code: 1)
          }
          #if CAPTURED_SHOWN || CANVAS_FIELD_EVENTS
            h.runPosted(shown: true)
          #else
            h.runPosted()
          #endif
        }
        walk[walk.count - 1]["fillTarget"] = [
          "accepted": count, "button": control is UIButton, "node": node.node,
        ]
      }
    #endif
    #if FIELD && IMAGES && CAPTURED_SHOWN && !CANVAS
      if let turn = step["image-field-turn"] {
        guard let edit = editField(h), let session = h.session, let snapshot = h.snapshot,
          let node = snapshot.node(edit.tag), let shown = snapshot.authority,
          h.acknowledgement == nil
        else {
          throw NSError(domain: "image field needs an acknowledged target", code: 1)
        }
        if turn == "post" {
          var target = ExactSceneTarget(
            revision: snapshot.header.revision, node: node.node, generation: node.generation)
          for text in ["a", "ab"] {
            edit.text = text
            h.dirtyFields[node.node] = (text, .input)
            var queued = false
            let accepted = Array(text.utf8).withUnsafeBufferPointer {
              exact_session_text(session, &target, shown.raw, $0.baseAddress, $0.count, &queued)
            }
            guard accepted && queued else {
              throw NSError(domain: "image field text did not queue", code: 1)
            }
          }
        }
        var ran = false
        guard exact_session_run_shown(session, &ran) && ran else {
          throw NSError(domain: "image field text did not run", code: 1)
        }
        h.take()
        walk[walk.count - 1]["imageFieldTurn"] = [
          "queued": exact_session_field_edit_queued(session, node.node, node.generation),
          "editor": edit.text ?? "",
        ]
      }
    #endif
    #if FIELD
      if step["probe-field-writes"] != nil {
        guard let field = editField(h) else {
          throw NSError(domain: "field write probe needs a mounted editor", code: 1)
        }
        _ = FieldWriteProbe(field)
      }
      if let edit = editField(h, named: step["editor"] ?? "Edit") {
        let probe = FieldWriteProbe.attached(to: edit)
        func undeliveredEdit(_ inject: () -> Void) {
          let action = #selector(SessionView.edit(_:))
          edit.removeTarget(h, action: action, for: .editingChanged)
          if let probe { edit.removeAction(probe.change, for: .editingChanged) }
          inject()
          if let probe { edit.addAction(probe.change, for: .editingChanged) }
          edit.addTarget(h, action: action, for: .editingChanged)
        }
        if step["secure-editor-trait"] != nil {
          undeliveredEdit { edit.isSecureTextEntry = true }
        }
        if let text = step["append-text"], let probe {
          guard edit.isFirstResponder || edit.becomeFirstResponder() else {
            throw NSError(domain: "echo walk needs a focused editor", code: 1)
          }
          undeliveredEdit { edit.insertText(text) }
          edit.sendActions(for: .editingChanged)
          if let held = step["type-before-answer"] {
            let checkpoint = walk.count - 1
            undeliveredEdit { edit.insertText(held) }
            if step["deliver-held"] != nil { edit.sendActions(for: .editingChanged) }
            try observeEcho(h, edit, checkpoint, refocus: step["refocus-before-answer"])
          }
          if step["blur-before-answer"] != nil && !edit.resignFirstResponder() {
            throw NSError(domain: "echo walk could not blur the editor", code: 1)
          }
          probe.writes = 0
          if let route = step["leave-before-answer"] { controller.open(route) }
        }
        if let value = step["field-generation"] {
          #if DEVELOPMENT
            walk[walk.count - 1]["turnsBefore"] = try turns(h).count
          #endif
          edit.text = value
          edit.sendActions(for: .editingChanged)
        }
        if let values = step["edits"] {
          for value in values.split(separator: ",") {
            edit.text = String(value)
            edit.sendActions(for: .editingChanged)
          }
        }
        if let value = step["buffer-before-ack"] {
          let checkpoint = walk.count - 1
          DispatchQueue.main.async {
            self.walk[checkpoint]["ackBeforeBuffer"] = h.acknowledgement != nil
            self.walk[checkpoint]["textBeforeBuffer"] = edit.text
            self.walk[checkpoint]["modelBeforeBuffer"] = h.views.values.compactMap {
              ($0 as? UILabel)?.text
            }
            .first { $0.hasPrefix("Model:") }
            edit.text = value
          }
        }
        if let count = step["animated-edits"].flatMap(Int.init),
          let nav = h.navigation.values.first
        {
          let frame = h.frame
          _ = h.resize(frame.insetBy(dx: 1, dy: 0))
          let fade = CABasicAnimation(keyPath: "opacity")
          fade.fromValue = 0.4
          fade.toValue = 1
          fade.duration = 1
          nav.navigationBar.layer.add(fade, forKey: "field-bar-test")
          let checkpoint = walk.count - 1
          for index in 1...count {
            DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(50 + index * 25)) {
              if h.acknowledgement != nil && h.barsMoving() {
                let moving = self.walk[checkpoint]["editsDuringBar"] as? Int ?? 0
                self.walk[checkpoint]["editsDuringBar"] = moving + 1
              }
              edit.text = "Moving \(index)"
              edit.sendActions(for: .editingChanged)
              if h.failure?.text?.contains("QueueFull") == true {
                self.walk[checkpoint]["barRefusal"] = h.failure?.text
              }
            }
          }
        }
        if let value = step["candidate"] {
          undeliveredEdit {
            edit.setMarkedText(value, selectedRange: NSRange(location: 1, length: 0))
            edit.unmarkText()
            edit.selectedTextRange = edit.textRange(
              from: edit.endOfDocument, to: edit.endOfDocument)
          }
          edit.sendActions(for: .editingChanged)
        }
        if let value = step["edit"] {
          guard edit.isFirstResponder || edit.becomeFirstResponder() else {
            throw NSError(domain: "walk cannot become first responder for an edit", code: 1)
          }
          if let replacement = step["rewrite-reference"] {
            let reference = UITextField(frame: edit.frame)
            reference.text = value
            reference.selectedTextRange = reference.textRange(
              from: reference.endOfDocument, to: reference.endOfDocument)
            reference.text = replacement
            walk[walk.count - 1]["rewriteSelection"] = selection(reference)
          }
          edit.text = value
          edit.selectedTextRange = edit.textRange(from: edit.endOfDocument, to: edit.endOfDocument)
          edit.sendActions(for: .editingChanged)
          if step["completion-seed"] == "each-edit" { h.fieldCompletion(edit, .end) }
          if step["complete-before-ack"] != nil || step["return-before-ack"] != nil {
            let checkpoint = walk.count - 1
            DispatchQueue.main.async {
              if h.acknowledgement != nil {
                self.walk[checkpoint]["completionInFlight"] = h.snapshot?.header.revision
              }
              if let next = step["edit-before-ack"], let ack = h.acknowledgement {
                let loop = CFRunLoopGetMain()
                CFRunLoopRemoveObserver(loop, ack, .commonModes)
                if step["return-before-ack"] != nil {
                  self.walk[checkpoint]["returnBeforeAck"] =
                    edit.delegate?.textFieldShouldReturn?(edit) == false
                }
                edit.text = next
                edit.sendActions(for: .editingChanged)
                self.completeField(edit, h, seed: nil)
                DispatchQueue.main.async {
                  self.walk[checkpoint]["secondEditRanBeforeAck"] =
                    h.acknowledgement != nil && h.postedRuns == 0
                  CFRunLoopAddObserver(loop, ack, .commonModes)
                }
                return
              }
              self.completeField(edit, h, seed: step["completion-seed"])
              if step["refocus-before-ack"] != nil {
                self.walk[checkpoint]["refocusedBeforeAck"] =
                  !edit.isFirstResponder && edit.becomeFirstResponder() && h.acknowledgement != nil
              }
            }
          }
          if step["fill"].flatMap(Int.init) != nil {
            let checkpoint = walk.count - 1
            walk[checkpoint]["afterRefusedEdit"] = edit.text
            walk[checkpoint]["editRefusal"] = h.failure?.text
          }
        }
        if let value = step["compose"] ?? step["compose-undelivered"] {
          guard edit.becomeFirstResponder() else {
            throw NSError(domain: "walk cannot compose", code: 1)
          }
          if step["continue-readonly"] != nil {
            guard let node = h.snapshot?.node(edit.tag), node.flags & SceneFlag.fieldReadonly != 0,
              edit.markedTextRange != nil,
              edit.delegate?.textField?(
                edit, shouldChangeCharactersIn: NSRange(location: 0, length: 0),
                replacementString: value) == true
            else { throw NSError(domain: "UIKit must permit the marked readonly edit", code: 1) }
          }
          func compose() {
            if step["replace-composition"] != nil {
              edit.selectedTextRange = edit.textRange(
                from: edit.beginningOfDocument, to: edit.endOfDocument)
            }
            edit.setMarkedText(value, selectedRange: NSRange(location: 1, length: 0))
          }
          if step["compose-undelivered"] != nil { undeliveredEdit(compose) } else { compose() }
        }
        if step["deliver-marked"] != nil { edit.sendActions(for: .editingChanged) }
        if step["drop-composition-capture"] != nil {
          let id = UInt32(clamping: edit.tag)
          guard h.compositionCapture(id, extending: FieldCapture()).isSecure else {
            throw NSError(domain: "the seed needs a secure composition to post", code: 1)
          }
          h.clearCompositionCapture(id)
        }
        if step["unmark"] != nil || step["commit-marked"] != nil {
          // Ending composition need not deliver another edit.
          undeliveredEdit { edit.unmarkText() }
          if step["reconcile-selection"] != nil {
            edit.delegate?.textFieldDidChangeSelection?(edit)
          }
          if step["commit-marked"] != nil {
            let id = UInt32(clamping: edit.tag)
            let restore = step["restore-completion-capture"] != nil
            let held =
              restore ? h.compositionCapture(id, extending: FieldCapture()) : FieldCapture()
            walk[walk.count - 1]["committedBuffer"] = edit.text
            edit.sendActions(for: .editingChanged)
            if let fresh = step["fresh-edit-after-completion"] {
              walk[walk.count - 1]["reconciliationPending"] = h.composingFields[id] != nil
              if restore {
                guard held.isSecure, h.composingFields[id] != nil,
                  !h.compositionCapture(id, extending: FieldCapture()).isSecure
                else {
                  throw NSError(domain: "the seed needs a consumed completion capture", code: 1)
                }
                h.retainCompositionCapture(id, held)
              }
              edit.text = fresh
              edit.sendActions(for: .editingChanged)
            }
          }
        }
        if let value = step["undelivered"] {
          guard edit.markedTextRange == nil else {
            throw NSError(domain: "walk edit has marked text", code: 1)
          }
          edit.text = value
        }
        if step["complete-field"] != nil { completeField(edit, h, seed: step["completion-seed"]) }
      }
      if let secret = step["edit-secure-field"] {
        guard
          let field = h.views.values.compactMap({ $0 as? UITextField })
            .first(where: { $0.accessibilityLabel == "Secret" }),
          field.isSecureTextEntry, field.becomeFirstResponder()
        else {
          throw NSError(domain: "capture walk needs a focused secure field", code: 1)
        }
        field.text = secret
        field.sendActions(for: .editingChanged)
      }
      try walkFieldKeys(step, h)
    #endif
    #if CLOCK
      if let wake = step["wake"] { try wakeFieldClock(h, advance: wake == "now") }
    #endif
    #if ALERTS
      if let name = step["show-dialog"] {
        guard let snapshot = h.snapshot,
          let id = h.dialogues.controllers.keys.first(where: { snapshot.name($0) == name })
        else {
          throw NSError(domain: "walk dialog absent: \(name)", code: 1)
        }
        h.dialogues.show(id)
      }
      if let attempt = step["dismiss-sheet"] {
        guard let sheet = h.dialogues.owner(), let presenter = sheet.presentingViewController,
          let presentation = sheet.presentationController, let session = h.session
        else {
          throw NSError(domain: "dismissal walk needs a presented session sheet", code: 1)
        }
        let checkpoint = walk.count - 1
        let previous = h.dialogues.request
        h.dialogues.presentationControllerDidAttemptToDismiss(presentation)
        walk[checkpoint]["dismissalPosted"] =
          h.dialogues.request == previous ? 0 : h.dialogues.request
        if attempt == "retire" {
          let visit = UInt32(clamping: presenter.view.tag)
          let viewport = h.viewport
          guard h.dialogues.controllers[visit] === presenter else {
            throw NSError(
              domain: "dismissal walk needs a visit presenter below the session sheet", code: 1)
          }
          h.open("/second")
          walk[checkpoint]["visitRetired"] = h.dialogues.controllers[visit] == nil
          _ = h.resize(h.frame.insetBy(dx: 12, dy: 0))
          walk[checkpoint]["dismissalResized"] = h.viewport != viewport
          var decision = ExactSceneNativeDecision()
          if exact_session_native_decision(session, &decision) {
            walk[checkpoint]["decisionAtResize"] = decision.request
          }
        }
      }
    #endif
    #if ALERTS
      if let source = step["replace-dialog-generation"] {
        guard let held = h.snapshot, let owner = h.dialogues.owner(),
          owner.presentingViewController != nil, let node = held.node(owner.view.tag),
          var fixture = try JSONSerialization.jsonObject(with: Data(source.utf8)) as? [String: Any]
        else {
          throw NSError(domain: "generation check needs a presented dialog", code: 1)
        }
        let header = held.header
        fixture["header"] = [
          "session": header.session, "revision": header.revision + 1, "base": 0,
          "schema": header.schema, "generation": header.generation, "whole": 1,
          "tables": header.tables, "roots": 1,
        ]
        fixture["nodes"] = [
          [
            "node": node.node, "generation": node.generation + 1, "kind": node.kind,
            "flags": node.flags, "x": node.x, "y": node.y, "width": node.width,
            "height": node.height, "children_offset": 1, "children_count": 0,
          ]
        ]
        fixture["children"] = [node.node]
        let data = try JSONSerialization.data(withJSONObject: fixture)
        guard
          let raw = data.withUnsafeBytes({ b in
            exact_revision_fixture(b.bindMemory(to: UInt8.self).baseAddress, b.count)
          })
        else {
          throw NSError(domain: "replacement generation fixture did not decode", code: 1)
        }
        let replacement = Snapshot()
        try replacement.apply(Revision(raw))
        guard replacement.node(node.node)?.generation == node.generation + 1 else {
          throw NSError(domain: "replacement generation did not apply", code: 1)
        }
        #if CAPTURED_SHOWN
          replacement.authority = held.authority
        #endif
        h.snapshot = replacement
        h.dialogues.close(node.node)
        h.snapshot = held
      }
    #endif
    #if FIELD && ALERTS
      if step["retire"] != nil || step["reopen-sheet"] != nil {
        try retireVisitSheet(reopen: step["reopen-sheet"], h)
      }
    #endif
    #if FIELD
      if step["dispose-secure-field"] != nil {
        guard let field = editField(h), field.isSecureTextEntry else {
          throw NSError(domain: "dispose check needs a mounted secure field", code: 1)
        }
        field.text = "Pending"
        field.sendActions(for: .editingChanged)
        h.dispose()
        walk[walk.count - 1]["disposedField"] =
          h.session == nil && (field.text ?? "").isEmpty
      }
    #endif
    if let name = step["press"] {
      guard
        let c = h.views.values.compactMap({ $0 as? UIControl }).first(where: {
          $0.accessibilityLabel == name
        })
      else { throw NSError(domain: "walk control absent: \(name)", code: 1) }
      let r = c.convert(c.bounds, to: window)
      let front = window.hitTest(CGPoint(x: r.midX, y: r.midY), with: nil)
      guard front === c else {
        let cover = front.map { "\(type(of: $0)) \($0.convert($0.bounds, to: window))" }
        throw NSError(
          domain: "walk control covered: \(name) \(r) by \(cover ?? "nothing")", code: 1)
      }
      c.sendActions(for: .touchUpInside)
      #if FIELD
        if let waiting = step["press-before-ack"] {
          guard
            let button = h.views.values.compactMap({ $0 as? UIControl }).first(where: {
              $0.accessibilityLabel == waiting
            }), let editor = editField(h), editor.isFirstResponder
          else {
            throw NSError(
              domain: "the waiting publication needs a button and focused editor", code: 1)
          }
          let checkpoint = walk.count - 1
          DispatchQueue.main.async {
            guard let ack = h.acknowledgement else { return }
            let loop = CFRunLoopGetMain()
            CFRunLoopRemoveObserver(loop, ack, .commonModes)
            self.walk[checkpoint]["pressHeldRevision"] = h.snapshot?.header.revision
            let returns = step["return-before-waiting-press"] != nil
            if returns {
              self.walk[checkpoint]["returnBeforeWaitingPress"] =
                editor.delegate?.textFieldShouldReturn?(editor) == false
            }
            button.sendActions(for: .touchUpInside)
            if !returns { self.completeField(editor, h, seed: nil) }
            DispatchQueue.main.async {
              self.walk[checkpoint]["pressRanBeforeAck"] =
                h.acknowledgement != nil && h.postedRuns == 0
              CFRunLoopAddObserver(loop, ack, .commonModes)
            }
          }
        }
      #endif
    }
  }
  #if NATIVE_HINTS && (!CAPTURED_SESSION || CAPTURED_SHOWN)
    private func postActivation(
      _ h: SessionView, _ session: UnsafeMutableRawPointer, _ target: inout ExactSceneTarget
    ) -> Bool {
      #if CAPTURED_SHOWN || CANVAS_FIELD_EVENTS
        guard let authority = h.snapshot?.authority else { return false }
        var queued = false
        #if CANVAS_FIELD_EVENTS
          return exact_canvas_post_native(
            session, &target, authority.raw, SceneNativeEvent.activate.rawValue, 0, nil, 0, &queued)
            && queued
        #else
          return exact_session_native(
            session, &target, authority.raw, SceneNativeEvent.activate.rawValue, 0, nil, 0, &queued)
            && queued
        #endif
      #else
        var empty: UInt8 = 0
        return exact_session_native(
          session, &target, SceneNativeEvent.activate.rawValue, 0, &empty, 0)
      #endif
    }
  #endif
  #if FIELD && ALERTS
    private func retireVisitSheet(reopen draft: String?, _ h: SessionView) throws {
      guard let session = h.session, let snapshot = h.snapshot, let field = editField(h),
        let node = snapshot.node(field.tag), let sheet = h.dialogues.owner(),
        sheet.presentingViewController != nil, let dialog = snapshot.node(sheet.view.tag)
      else {
        throw NSError(domain: "reopen check needs a presented sheet with a draft", code: 1)
      }
      var target = ExactSceneTarget(
        revision: snapshot.header.revision, node: node.node, generation: node.generation)
      for _ in 0..<16 {
        guard postActivation(h, session, &target) else {
          throw NSError(domain: h.sessionError(), code: 1)
        }
      }
      // Hold the real queue until the tab switch, or until the sheet is presented again.
      let checkpoint = walk.count - 1
      walk[checkpoint]["fullAtRetirement"] =
        !postActivation(h, session, &target) && h.sessionError().contains("QueueFull")
      h.open("/second")
      walk[checkpoint]["retirementRefusal"] = h.failure?.text
      guard draft != nil else {
        for _ in 0..<16 { h.runPosted() }
        return
      }
      DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(400)) {
        h.open("/")
        self.walk[checkpoint]["sameSheet"] =
          h.snapshot?.node(dialog.node)?.generation == dialog.generation
        var probe = ExactSceneTarget(
          revision: snapshot.header.revision, node: node.node, generation: node.generation)
        self.walk[checkpoint]["fullAtReopen"] =
          !self.postActivation(h, session, &probe) && h.sessionError().contains("QueueFull")
        h.dialogues.show(dialog.node)
        self.walk[checkpoint]["reopenNode"] = dialog.node
        for _ in 0..<16 { h.runPosted() }
        #if DEVELOPMENT
          if h.seeded("dialog-retries-refused-retirement") {
            if let retired = snapshot.nativeTarget(dialog.node) {
              DispatchQueue.main.async { h.nativeInput(retired, .close) }
            }
          }
        #endif
      }
    }
  #endif
}
