import UIKit

/// How a stack goes forward and back: pushes, pops, and a Back that is still under way.
extension SessionView {
  func settledTop(_ nav: UINavigationController) -> UIViewController? {
    guard let current = nav.topViewController, current.viewIfLoaded?.window != nil,
      !nav.view.isHidden, nav.visibleViewController === current, nav.transitionCoordinator == nil
    else { return nil }
    return current
  }

  /// The page that a push or a pop can start from. A zoom goes on from where it is.
  func movableTop(_ nav: UINavigationController) -> UIViewController? {
    settledTop(nav) ?? zoomingTop(nav)
  }

  func stagePop(
    _ stack: [UIViewController], on nav: UINavigationController, from current: UIViewController,
    outlet: UInt32
  ) -> Bool {
    guard let destination = stack.last, let layer = current.viewIfLoaded?.layer,
      departingLayers.contains(layer), nav.viewControllers.dropLast().elementsEqual(stack)
    else { return false }
    pendingPops[outlet] = destination
    return true
  }

  func columnStack(
    _ stack: [UIViewController], on nav: UINavigationController, column: UInt32
  ) -> [UIViewController] {
    let stack = withChoices(stack, on: nav)
    return column == 1 ? searchDetailStack(nav, stack) ?? stack : stack
  }

  func singlePush(_ stack: [UIViewController], on nav: UINavigationController) -> UIViewController?
  {
    let previous = nav.viewControllers
    guard stack.count == previous.count + 1, let destination = stack.last,
      destination.parent == nil, stack.dropLast().elementsEqual(previous)
    else { return nil }
    return destination
  }

  func pushAnimated(
    _ destination: UIViewController, _ entry: ExactSceneEntry?, on nav: UINavigationController
  ) {
    withAnimationsEnabled {
      #if NAV_CHROME
        pushWithChrome(destination, entry, on: nav)
      #else
        nav.pushViewController(destination, animated: true)
      #endif
      // UIKit starts the push during layout. Restoring suppression first cuts to the destination.
      nav.view.layoutIfNeeded()
    }
  }
  func transitionAwaitsBack(
    _ nav: UINavigationController?, from: UIViewController?, to: UIViewController?,
    entries: [ExactSceneEntry]? = nil
  ) -> Bool {
    guard let nav, let from, let to, nav.topViewController === to,
      let entries = entries ?? popStack(nav)?.1, let top = entries.last,
      let previous = entries.dropLast().last
    else { return false }
    return controllers[top.visit] === from && controllers[previous.visit] === to
  }
  func recordInteractiveDeferral(
    nav: UINavigationController, desiredStack: [UIViewController], key: UInt32, modal: Bool,
    modalTopmost: Bool, coordinator: UIViewControllerTransitionCoordinator
  ) {
    let navId = ObjectIdentifier(nav)
    let coordId = ObjectIdentifier(coordinator)
    var before = nav.viewControllers
    if let from = coordinator.viewController(forKey: .from),
      !before.contains(where: { $0 === from })
    {
      before.append(from)
    }
    let same = desiredStack == before.filter { routePage($0) === $0 }
    interactiveDivergedNavs[navId] = modalTopmost && same ? nil : coordId
    let pending =
      modal ? \SessionView.interactiveReconcileModals : \SessionView.interactiveReconcileOutlets
    guard self[keyPath: pending][key] != coordId else { return }
    self[keyPath: pending][key] = coordId
    awaitInteractiveCoordinator(
      coordinator, on: nav,
      isActive: { [weak self] in self?[keyPath: pending][key] == coordId },
      completion: { [weak self] cancelled, from, to in
        guard let self, self[keyPath: pending][key] == coordId else { return }
        self[keyPath: pending][key] = nil
        let current = modal ? self.modals.navigation[key] : self.navigation[key]
        let id = current.map(ObjectIdentifier.init)
        let diverged = id.flatMap { self.interactiveDivergedNavs[$0] } == coordId
        if diverged, let id { self.interactiveDivergedNavs[id] = nil }
        guard self.snapshot != nil, !self.installing else { return }
        guard diverged || cancelled || !self.transitionAwaitsBack(current, from: from, to: to)
        else { return }
        if let id, self.interactiveChromeCoords[id] == coordId {
          self.interactiveChromeCoords[id] = nil
        }
        self[keyPath: self.pendingBar(modal)][key] = nil
        self.reconcileEntriesWithoutAnimation()
      })
  }
  func pendingBar(_ modal: Bool) -> ReferenceWritableKeyPath<SessionView, [UInt32: Bool]> {
    modal ? \.pendingModalBarHidden : \.pendingBarHidden
  }
  func reconcileEntriesWithoutAnimation() {
    UIView.performWithoutAnimation {
      try? presentEntries(animatePush: false)
      #if BACK_GUARDS
        if backGuardsActive, let entries = snapshot?.entries { applyBackGuards(entries) }
      #endif
      #if NAV_CHROME
        applyNavigationChrome(changed: true, coverage: [])
      #endif
    }
  }
  func finishPendingPops() {
    func pop(_ nav: UINavigationController?, hidden: Bool?, modal: Bool) {
      guard let nav else { return }
      let animated = !UIAccessibility.isReduceMotionEnabled
      nav.popViewController(animated: animated)
      #if DEVELOPMENT
        if !modal, let transition = nav.transitionCoordinator, transition.isAnimated {
          worked("back-pop-ms", UInt32(transition.transitionDuration * 1000))
        }
      #endif
      if let hidden, nav.isNavigationBarHidden != hidden {
        nav.setNavigationBarHidden(hidden, animated: animated)
      }
    }
    let pops = pendingPops
    pendingPops.removeAll()
    for (outlet, destination) in pops {
      let hidden = pendingBarHidden.removeValue(forKey: outlet)
      guard let nav = destination.navigationController,
        nav.viewControllers.dropLast().last === destination
      else { continue }
      pop(nav, hidden: hidden, modal: false)
    }
    let modalPops = pendingModalPops
    pendingModalPops.removeAll()
    for group in modalPops {
      pop(
        modals.navigation[group], hidden: pendingModalBarHidden.removeValue(forKey: group),
        modal: true)
    }
  }
  func primaryPopEntries(_ outlet: UInt32) -> [ExactSceneEntry] {
    entriesForPop(outlet, column: splitColumnCount(outlet) > 1 ? 0 : nil)
  }

  func popStack(_ navigationController: UINavigationController) -> (
    UInt32, [ExactSceneEntry]
  )? {
    if let group = modals.group(of: navigationController), let outlet = modals.outlets[group] {
      guard modalEntryGroups().last?.group == group else { return nil }
      return (outlet, (snapshot?.entries ?? []).filter { $0.modal_group == group })
    }
    guard modalEntryGroups().isEmpty else { return nil }
    if let outlet = navigation.first(where: { $0.value === navigationController })?.key {
      return (outlet, primaryPopEntries(outlet))
    }
    guard let owner = splitColumnOwner(navigationController) else { return nil }
    return (owner.outlet, entriesForPop(owner.outlet, column: owner.column))
  }

  func interceptBack(_ outlet: UInt32, count: UInt32 = 1) -> Bool {
    #if BACK_GUARDS && DEVELOPMENT
      operationWork["back-deliveries", default: 0] += 1
    #endif
    #if RESIDENT
      hostWitness.delivered()
    #endif
    #if DEVELOPMENT
      if let session = session {
        navigationTrace.append([
          "phase": "postBack", "url": stringBytes { exact_session_url(session, $0) },
        ])
      }
      if let sink = backSink {
        for _ in 0..<max(1, count) { sink(outlet) }
        return true
      }
    #endif
    return false
  }
  func postBack(_ outlet: UInt32, dismissModal: (UInt64, UInt32)? = nil) {
    if interceptBack(outlet, count: dismissModal?.1 ?? 1) { return }
    guard let session else { return refuse("pop needs an event sink; attach a session") }
    let ok =
      dismissModal.map { exact_session_dismiss_modal(session, $0.0, $0.1) }
      ?? exact_session_back(session)
    guard ok else { return refuse(sessionError()) }
    runPosted()
  }
}

private func zoomingTop(_: some UINavigationController) -> UIViewController? { nil }
