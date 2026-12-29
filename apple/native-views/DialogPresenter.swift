import UIKit

/// A press can start a call and also open or close a dialog. The host runs the dialog's command
/// when it acknowledges the revision of the press, after the call has started.
@MainActor func dialogWait(_ host: SessionView) -> (() async -> Void)? {
  { [weak host] in
    // The next revision is taken one turn after an acknowledgement, so settled has to hold twice.
    var settled = false
    for _ in 0..<modalRetryLimit {
      // A finger can hold a sheet halfway. That call is refused at once.
      guard let front = host.map({ $0.dialogues.owner() }),
        front?.transitionCoordinator?.initiallyInteractive != true
      else { return }
      if host.map(dialogsSettled) == true {
        if settled { return }
        settled = true
        await withCheckedContinuation { next in DispatchQueue.main.async { next.resume() } }
      } else {
        settled = false
        do { try await Task.sleep(for: .seconds(modalRetryDelay)) } catch { return }
      }
    }
  }
}

@MainActor func dialogsSettled(_ host: SessionView) -> Bool {
  host.acknowledgement == nil && host.dialogues.settled
    && host.dialogues.owner()?.transitionCoordinator == nil
}

/// The open dialog in front, if no other screen is over it and the button is outside it.
@MainActor func frontDialog(
  _ host: SessionView, outside path: ArraySlice<PresentationMount>
) -> PresentationMount? {
  let front = host.dialogues.owner()
  guard let id = host.dialogues.controllers.first(where: { $0.value === front })?.key,
    !path.contains(where: { $0.node == id }), let generation = host.snapshot?.node(id)?.generation
  else { return nil }
  return (id, generation)
}

/// A dialog that no page contains opens over the page in front. That page follows it in `path`.
@MainActor func addPageBehindDialog(_ host: SessionView, _ path: inout [PresentationMount]) {
  guard let scene = host.snapshot,
    let dialog = path.lastIndex(where: { host.dialogues.row($0.node) != nil }),
    let page = scene.entries.last(where: {
      !exact_snapshot_navigation_covered(scene.raw, $0.node)
    }), let row = scene.node(page.node)
  else { return }
  path[(dialog + 1)...] = [(page.node, row.generation)]
}

@MainActor func isClosedDialog(_ host: SessionView, _ id: UInt32) -> Bool {
  dialogPresentationOwner(host, id, false, containing: false).map { $0() == nil } ?? false
}

@MainActor func dialogPresentationOwner(
  _ host: SessionView, _ id: UInt32, _ starting: Bool, containing: Bool
)
  -> (() -> UIViewController?)?
{
  guard host.dialogues.row(id) != nil else { return nil }
  return {
    guard let dialog = host.dialogues.controllers[id], !host.dialogues.isRetiring(dialog)
    else { return nil }
    if let banner = dialog.viewIfLoaded as? DialogHost.Banner {
      // The page presents over the banner, but UIKit requires children of the
      // banner's view to belong to the controller that owns that view.
      guard let page = host.dialogues.bannerOwner(banner, starting: starting) else { return nil }
      return containing ? dialog : page
    }
    return dialog.presentingViewController == nil ? nil : dialog
  }
}
