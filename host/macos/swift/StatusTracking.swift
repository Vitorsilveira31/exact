// AppKit owns the highlight. One delegate follows each status item's current opening.
final class MacStatusTracking {
  #if canImport(AppKit, _version: 2700)
    private var delegates: [UInt32: NSObject] = [:]
  #endif

  func sync(_ owner: MacStatusItems, _ item: NSStatusItem, _ id: UInt32, _ snapshot: Snapshot?)
    -> Bool
  {
    #if canImport(AppKit, _version: 2700)
      if #available(macOS 27, *) {
        let invocation: ExactSceneInvocation? = snapshot?.row(id, .invocation)
        if let invocation { owner.observed.insert(invocation.target) }
        guard let snapshot, item.menu == nil, item.button?.isEnabled == true,
          let inv = invocation,
          inv.command == 4 || inv.command == 6, snapshot.role(inv.target) != .menu,
          let dialog: ExactSceneDialog = snapshot.row(inv.target, .dialog), dialog.kind == 3
        else {
          if let old = delegates.removeValue(forKey: id) as? MacStatusDelegate {
            item.expandedInterfaceDelegate = nil
            old.close()
          }
          return false
        }
        if let old = delegates[id] as? MacStatusDelegate, old.target == inv.target {
          return true
        }
        let delegate = MacStatusDelegate(owner, inv.target)
        let old = delegates.updateValue(delegate, forKey: id) as? MacStatusDelegate
        item.expandedInterfaceDelegate = delegate
        old?.close()
        return true
      }
    #endif
    return false
  }
}

#if canImport(AppKit, _version: 2700)
  @available(macOS 27, *)
  private final class MacStatusDelegate: NSObject,
    @preconcurrency NSStatusItemExpandedInterfaceDelegate
  {
    weak var owner: MacStatusItems?
    let target: UInt32
    private weak var opening: MacDialogOpening?
    private var active: NSStatusItemExpandedInterfaceSession?

    init(_ owner: MacStatusItems, _ target: UInt32) {
      self.owner = owner
      self.target = target
    }

    @MainActor func statusItem(
      _ item: NSStatusItem, didBegin session: NSStatusItemExpandedInterfaceSession
    ) {
      guard item.expandedInterfaceDelegate === self, let owner, let button = item.button,
        let dialogs = owner.host?.dialogHostStorage as? MacDialogHost
      else { return session.cancel() }
      if dialogs.statusPopover(target, from: button.tag) == nil {
        dialogs.allowStatusReopen(target)
        owner.press(button)
      }
      guard item.expandedInterfaceDelegate === self,
        let panel = dialogs.statusPopover(target, from: button.tag)
      else { return session.cancel() }
      active = session
      guard opening !== panel else { return }
      opening = panel
      let detach = panel.detach
      panel.detach = { [weak self, weak panel] in
        detach?()
        guard let self, self.opening === panel else { return }
        self.opening = nil
        let session = self.active
        self.active = nil
        session?.cancel()
      }
    }

    @MainActor func statusItemDidEndExpandedInterfaceSession(_ item: NSStatusItem, animated: Bool) {
      // AppKit clears the session before calling us. A non-nil session belongs to a reopen.
      guard item.expandedInterfaceSession == nil else { return }
      active = nil
      close()
    }

    func close() {
      guard let opening, let dialogs = owner?.host?.dialogHostStorage as? MacDialogHost,
        dialogs.stack.contains(where: { $0 === opening })
      else { return }
      dialogs.dismissDialog(target, notifyClose: true)
    }
  }
#endif
