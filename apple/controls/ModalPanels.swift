import UIKit

// A presentation change can move the inert boundary without a scene revision.
@MainActor func dialogPanelMode(_ host: SessionView?, _ id: UInt32, _ modal: Bool?) -> Bool {
  guard let host, let s = host.snapshot else { return false }
  guard let modal else { return exact_snapshot_modal_dialog(s.raw, id) }
  let allowed = exact_snapshot_dialog_can_open(s.raw, id, modal)
  if exact_snapshot_set_modal_panel(s.raw, id, allowed && modal) {
    host.applyInputGates(Set(s.subtree([id])), s, s.inert, s.inert)
  }
  return allowed
}
