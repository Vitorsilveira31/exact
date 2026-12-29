import AppKit

/// Linked only with a list that has `bind=`. A click on a row gives its list the keys, as in
/// AppKit's table, unless the row leaves the focus where it is.
@MainActor func focusMacList(_ row: SceneControlView) {
  guard let scene = row.enclosingSessionView()?.snapshot, let window = row.window,
    selectionState(scene, row.nodeId) & macBoundRowMask != 0, !macRetainsFocus(scene, row.nodeId)
  else { return }
  let owners = sequence(first: row as NSView, next: \.superview)
  guard let list = owners.lazy.compactMap(macListKeyView).first, window.firstResponder !== list
  else { return }
  window.makeFirstResponder(list)
}

/// Rows start or stop offering selection, so their list joins the Tab stops or leaves them.
@MainActor func macListStopsChanged(_ revision: Revision, _ before: Snapshot) -> Bool {
  // On the list itself the bit says that its Delete has a row.
  revision.roles.contains {
    $0.state & macBoundListMask == 0
      && (($0.state ^ selectionState(before, $0.node)) & macBoundRowMask) != 0
  }
    || revision.removals.contains {
      $0.table == SceneTable.authored.rawValue
        && selectionState(before, UInt32(truncatingIfNeeded: $0.key)) & macBoundRowMask != 0
    }
}

/// `NSScrollView` hands the focus to its document view, so a list is a Tab stop as that view.
@MainActor func macListKeyView(_ view: NSView) -> NSView? {
  let document = view as? FlippedDocumentView ?? (view as? SceneScrollView)?.flippedDoc
  return document?.selects == true ? document : nil
}

/// A list keeps the focus when the app ends selecting. Tab goes on from its place in the page.
@MainActor func macListTabOrigin(_ view: NSView) -> UInt32? {
  (view as? FlippedDocumentView)?.scrollOwner?.nodeId
}

/// A list that has the focus. Its own `keydown` hears a key before one around it.
@MainActor func macListKeyNode(_ focused: NSResponder?) -> UInt32? {
  guard let document = focused as? FlippedDocumentView, document.selects else { return nil }
  return document.scrollOwner?.nodeId
}

@MainActor private func selectionState(_ scene: Snapshot, _ id: UInt32) -> UInt32 {
  let authored: ExactSceneAuthored? = scene.row(id, .authored)
  return authored?.state ?? 0
}

extension FlippedDocumentView {
  // Without a selection in the state its rows do not offer one, and the list has no keys.
  fileprivate var selects: Bool {
    guard let scroll = scrollOwner, let scene = scroll.host?.snapshot,
      selectionState(scene, scroll.nodeId) & macBoundListMask != 0
    else { return false }
    return scene.children(scroll.nodeId).contains { child in
      ([child] + scene.children(child)).contains {
        selectionState(scene, $0) & macBoundRowMask != 0
      }
    }
  }

  override var acceptsFirstResponder: Bool { selects }

  /// The list has `delete=` and a selection.
  private var deletes: Bool {
    guard selects, let scroll = scrollOwner, let scene = scroll.host?.snapshot else { return false }
    return selectionState(scene, scroll.nodeId) & macBoundRowMask != 0
  }

  // Edit > Select All and Edit > Delete look for the first responder that has the method.
  override func responds(to selector: Selector!) -> Bool {
    switch selector {
    case #selector(selectAll(_:)): return selects
    case #selector(NSText.delete(_:)): return deletes
    default: return super.responds(to: selector)
    }
  }

  override func selectAll(_ sender: Any?) { move(8) }
  @objc func delete(_ sender: Any?) { move(16) }

  override func keyDown(with event: NSEvent) {
    let keys: [NSEvent.SpecialKey] = [.upArrow, .downArrow, .home, .end, .pageUp, .pageDown]
    let key = event.specialKey
    let erases =
      (key == .delete || key == .deleteForward) && deletes
      && event.modifierFlags.isDisjoint(with: [.command, .control, .option])
    guard selects, let scroll = scrollOwner, let host = scroll.host, let key,
      erases || keys.contains(key)
    else { return super.keyDown(with: event) }
    // An app's `keydown` hears the key first and can prevent what the list does with it.
    if host.editorData.delivered !== event, host.dispatchMacKeyEvent(event, defaultOf: self) {
      return
    }
    let clip = scroll.contentView
    let (at, end) = (clip.scrollPosition, clip.scrollRange.height)
    let page = max(1, clip.bounds.height - scroll.verticalPageScroll)
    func show(_ y: CGFloat) {
      let target = min(end, max(0, y))
      guard target != at.y else { return }
      MacScrollDrag.arm(scroll)
      MacScrollDrag.moved(scroll)
      scroll.revealPosition(CGPoint(x: at.x, y: target))
      MacScrollDrag.finish(scroll)
    }
    switch key {
    // A key that stays down deletes once.
    case .delete, .deleteForward: if !event.isARepeat { delete(nil) }
    case .home: show(0)
    case .end: show(end)
    case .pageUp: show(at.y - page)
    case .pageDown: show(at.y + page)
    default:
      // The bits of `keys` in the engine's `selection.rs`.
      let flags = event.modifierFlags
      move(
        (key == .upArrow ? 1 : 0) | (flags.contains(.shift) ? 2 : 0)
          | (flags.contains(.option) ? 4 : 0))
    }
  }

  private func move(_ key: Int) {
    guard let scroll = scrollOwner, let host = scroll.host, let session = host.session else {
      return
    }
    host.flushPendingFocusOut()
    guard let scene = host.snapshot, let node = scene.node(scroll.nodeId) else { return }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: node.node, generation: node.generation)
    let kind = SceneNativeEvent.controlchange.rawValue
    if postAppNativeEvent(session, target, kind, String(key), scene) || !macCoreOffMain {
      host.take()
    }
  }
}
