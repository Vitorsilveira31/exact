import Foundation

extension SessionView: AppWorkerOwner {
  private var queryKey: UnsafeRawPointer {
    unsafeBitCast(AppWorker.self, to: UnsafeRawPointer.self)
  }

  fileprivate var queries: AppWorker? {
    get { objc_getAssociatedObject(self, queryKey) as? AppWorker }
    set {
      objc_setAssociatedObject(self, queryKey, newValue, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
  }

  func workerDidWake(_ wake: AppWorker.Wake, refused: Bool) {
    guard queries?.wake === wake else { return }
    take()
  }
}

@MainActor func installIbexCarrier(_ screen: ScreenController, _ view: SessionView) {
  view.queries = AppWorker(owner: view, plan: .init(start: nil, count: 0), ibc: Data())
  if view.queries == nil {
    view.refuse("The Rust query worker could not start. Reopen this screen.")
  }
}

@MainActor func closeIbexCarrierHost(_ view: SessionView) {
  view.queries = nil
}

@MainActor func pumpQueries(_ view: SessionView) -> Bool {
  guard let session = view.session, let worker = view.queries else { return false }
  if !exact_mac_calls_pump(worker.raw, session) {
    view.queries = nil
    view.refuse("The Rust query worker stopped. Reopen this screen.")
  }
  return false
}
