import ObjectiveC
import UIKit

@MainActor private final class RefreshHostAssocKey {
  static let token = RefreshHostAssocKey()
}

@MainActor
private final class ExactRefreshControl: UIRefreshControl {
  weak var host: RefreshHost?
  var nodeId: UInt32 = 0

  override func didMoveToWindow() {
    super.didMoveToWindow()
    if window != nil {
      host?.flushPendingBeginRefreshing(for: nodeId)
    }
  }
}

/// Opt-in UIKit native pull-to-refresh presenter (`UIRefreshControl`, `P9` opt-in link unit,
/// `P12` session-scoped via associated object on `SessionView` with no process globals).
///
/// Ownership (`P12`): `Table::Refresh` owns the authoritative `refreshing` and `hasHandler` flags.
/// `RefreshHost` owns only transient UIKit presentation and pull-turn correlation state scoped to
/// its `SessionView`:
/// - `pendingBeginRefreshing`: defers `beginRefreshing()` until `scroll.window != nil`, flushed by
///   `flushPendingBeginRefreshingHook` in `apply()` and `ExactRefreshControl.didMoveToWindow()`.
/// - `awaitingPullTurn` / `awaitingTurnTarget` with session counters `scheduledPostedTurns` and
///   `completedPostedTurn`: hold a user-initiated `.valueChanged` spinner alive across unrelated
///   revisions until the pull's own `runPosted` turn settles with `acknowledgement == nil` and
///   `!entry.refreshing`.
///
/// Non-refresh apps omit this file completely and link zero symbols (`0 B` on `apps/hello`).
@MainActor
final class RefreshHost: NSObject {
  @MainActor private final class Entry {
    weak var scroll: UIScrollView?
    let control = ExactRefreshControl()
    var refreshing: Bool
    var hasHandler: Bool
    var pendingBeginRefreshing: Bool = false
    var heldGeneration: UInt32?
    var restTimer: Timer?
    var awaitingPullTurn: Bool = false
    var awaitingTurnTarget: UInt64 = 0

    var moving: Bool {
      guard let scroll, scroll.window != nil else { return false }
      return scroll.isDragging || scroll.isDecelerating
    }

    init(scroll: UIScrollView, refreshing: Bool, hasHandler: Bool) {
      self.scroll = scroll
      self.refreshing = refreshing
      self.hasHandler = hasHandler
    }
  }

  private var entries: [UInt32: Entry] = [:]
  private var nodeByControl: [ObjectIdentifier: UInt32] = [:]
  private var scheduledPostedTurns: UInt64 = 0
  private var completedPostedTurn: UInt64 = 0
  private weak var sessionView: SessionView?

  private init(sessionView: SessionView) {
    self.sessionView = sessionView
    super.init()
  }

  private static func assocKey() -> UnsafeRawPointer {
    UnsafeRawPointer(Unmanaged.passUnretained(RefreshHostAssocKey.token).toOpaque())
  }

  static func attached(to view: SessionView) -> RefreshHost? {
    objc_getAssociatedObject(view, assocKey()) as? RefreshHost
  }

  static func ensure(on view: SessionView) -> RefreshHost {
    if let existing = attached(to: view) { return existing }
    let host = RefreshHost(sessionView: view)
    objc_setAssociatedObject(view, assocKey(), host, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return host
  }

  static func detach(from view: SessionView) {
    guard let host = attached(to: view) else { return }
    for entry in host.entries.values {
      host.teardown(entry)
    }
    host.entries.removeAll()
    host.nodeByControl.removeAll()
    host.sessionView = nil
    objc_setAssociatedObject(view, assocKey(), nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  private func teardown(_ entry: Entry, keepingDisplay: Bool = false) {
    entry.restTimer?.invalidate()
    entry.control.host = nil
    nodeByControl.removeValue(forKey: ObjectIdentifier(entry.control))
    entry.control.removeTarget(self, action: #selector(handleValueChanged(_:)), for: .valueChanged)
    if !keepingDisplay {
      if entry.control.isRefreshing {
        entry.control.endRefreshing()
      }
      if let scroll = entry.scroll {
        if scroll.refreshControl === entry.control {
          scroll.refreshControl = nil
        }
        let bounce = scroll.keyboardDismissMode != .none
        if scroll.alwaysBounceVertical != bounce { scroll.alwaysBounceVertical = bounce }
      }
    }
    entry.scroll = nil
  }

  func sync(_ id: UInt32, row: ExactSceneRefresh, on session: SessionView) {
    let wantRefreshing = row.flags & 1 != 0
    let hasHandler = row.flags & 2 != 0
    guard hasHandler || wantRefreshing,
      let scroll = session.views[id] as? UIScrollView,
      !(scroll is UITextView)
    else {
      retire(id, view: session.views[id])
      return
    }
    sessionView = session
    if let entry = entries[id], entry.scroll === scroll {
      entry.hasHandler = hasHandler
      if scroll.refreshControl !== entry.control {
        scroll.refreshControl = entry.control
      }
      if !scroll.alwaysBounceVertical {
        scroll.alwaysBounceVertical = true
      }
      if wantRefreshing {
        entry.heldGeneration = nil
        entry.awaitingPullTurn = false
        if !entry.refreshing {
          entry.refreshing = true
          startRefreshingIfMounted(entry, scroll: scroll)
        } else if entry.pendingBeginRefreshing {
          startRefreshingIfMounted(entry, scroll: scroll)
        }
      } else if entry.refreshing {
        entry.refreshing = false
        entry.pendingBeginRefreshing = false
        entry.awaitingPullTurn = false
      }
      endIfIdle(entry)
      return
    }
    if let previous = entries.removeValue(forKey: id) {
      teardown(previous)
    }
    let entry = Entry(scroll: scroll, refreshing: wantRefreshing, hasHandler: hasHandler)
    let control = entry.control
    control.host = self
    control.nodeId = id
    control.addTarget(self, action: #selector(handleValueChanged(_:)), for: .valueChanged)
    if !scroll.alwaysBounceVertical {
      scroll.alwaysBounceVertical = true
    }
    scroll.refreshControl = control
    entries[id] = entry
    nodeByControl[ObjectIdentifier(control)] = id
    if wantRefreshing {
      startRefreshingIfMounted(entry, scroll: scroll)
    }
  }

  private func startRefreshingIfMounted(_ entry: Entry, scroll: UIScrollView) {
    if entry.control.isRefreshing {
      entry.pendingBeginRefreshing = false
      return
    }
    guard scroll.window != nil else {
      entry.pendingBeginRefreshing = true
      return
    }
    entry.control.beginRefreshing()
    entry.pendingBeginRefreshing = !entry.control.isRefreshing
  }

  func beginPostedTurn() -> UInt64 {
    scheduledPostedTurns &+= 1
    return scheduledPostedTurns
  }

  private func flushPending(_ entry: Entry) {
    guard entry.pendingBeginRefreshing else { return }
    guard entry.refreshing else {
      entry.pendingBeginRefreshing = false
      return
    }
    if let scroll = entry.scroll {
      startRefreshingIfMounted(entry, scroll: scroll)
    }
  }

  func flushPendingBeginRefreshing(for id: UInt32) {
    if let entry = entries[id] {
      flushPending(entry)
    }
  }

  func flushPendingBeginRefreshing() {
    for entry in entries.values {
      flushPending(entry)
    }
  }

  func reconcilePendingPulls(completedTurn: UInt64) {
    if completedTurn > completedPostedTurn {
      completedPostedTurn = completedTurn
    }
    flushPendingBeginRefreshing()
    guard sessionView?.acknowledgement == nil else { return }
    for entry in entries.values
    where entry.awaitingPullTurn && completedPostedTurn >= entry.awaitingTurnTarget {
      entry.awaitingPullTurn = false
      endIfIdle(entry)
    }
  }

  func retire(_ id: UInt32, view: UIView?, keepingDisplay: Bool = false) {
    guard !entries.isEmpty || !nodeByControl.isEmpty else { return }
    if let entry = entries.removeValue(forKey: id) {
      teardown(entry, keepingDisplay: keepingDisplay)
    }
    if let scroll = view as? UIScrollView, !(scroll is UITextView),
      let control = scroll.refreshControl,
      let owner = nodeByControl[ObjectIdentifier(control)], owner == id
    {
      (control as? ExactRefreshControl)?.host = nil
      nodeByControl.removeValue(forKey: ObjectIdentifier(control))
      control.removeTarget(self, action: #selector(handleValueChanged(_:)), for: .valueChanged)
      if !keepingDisplay {
        if control.isRefreshing { control.endRefreshing() }
        scroll.refreshControl = nil
      }
    }
  }

  func resetRecycled(_ id: UInt32, _ view: UIView) {
    retire(id, view: view)
    if let scroll = view as? UIScrollView, !(scroll is UITextView),
      let control = scroll.refreshControl,
      let otherId = nodeByControl[ObjectIdentifier(control)],
      let entry = entries.removeValue(forKey: otherId)
    {
      teardown(entry)
    }
  }

  // Removing the spinner's inset during a drag or bounce moves the rows under the finger.
  private func endIfIdle(_ entry: Entry) {
    guard !entry.refreshing, !entry.awaitingPullTurn, entry.heldGeneration == nil,
      entry.control.isRefreshing, !waitForRest(entry)
    else { return }
    entry.control.endRefreshing()
  }

  private func waitForRest(_ entry: Entry) -> Bool {
    guard entry.moving else { return false }
    guard entry.restTimer == nil else { return true }

    // Default mode skips tracking. Deceleration can outlast tracking, so check again.
    let timer = Timer(fire: Date(), interval: 0.05, repeats: true) {
      [weak self, weak entry] timer in
      MainActor.assumeIsolated {
        guard let self, let entry else { return timer.invalidate() }
        guard !entry.moving else { return }
        timer.invalidate()
        entry.restTimer = nil
        let generation = entry.heldGeneration
        entry.heldGeneration = nil
        if let generation,
          self.sessionView?.snapshot?.node(entry.control.nodeId)?.generation == generation
        {
          self.handleValueChanged(entry.control)
        } else {
          self.endIfIdle(entry)
        }
      }
    }
    entry.restTimer = timer
    RunLoop.main.add(timer, forMode: .default)
    return true
  }

  @objc private func handleValueChanged(_ control: UIRefreshControl) {
    guard let id = nodeByControl[ObjectIdentifier(control)],
      let entry = entries[id], entry.control === control, entry.heldGeneration == nil
    else { return }
    guard !entry.awaitingPullTurn, !entry.refreshing else { return }
    guard entry.hasHandler,
      let scroll = entry.scroll,
      let session = sessionView,
      session.views[id] === scroll,
      let snapshot = session.snapshot,
      let node = snapshot.node(id),
      !snapshot.inert(id),
      node.flags & SceneFlag.disabled == 0,
      let target = snapshot.nativeTarget(id)
    else {
      endIfIdle(entry)
      return
    }
    if waitForRest(entry) {
      entry.heldGeneration = node.generation
      return
    }
    entry.awaitingPullTurn = true
    let scheduledBefore = scheduledPostedTurns
    entry.awaitingTurnTarget = scheduledBefore &+ 1
    let posted = session.nativeInput(target, .refresh, reportError: false)
    if !posted {
      entry.awaitingPullTurn = false
      endIfIdle(entry)
      return
    }
    if entry.awaitingPullTurn && scheduledPostedTurns > scheduledBefore {
      entry.awaitingTurnTarget = scheduledPostedTurns
    }
  }
}

extension SessionView {
  func syncRefresh(_ id: UInt32) {
    if let snapshot, let row: ExactSceneRefresh = snapshot.row(id, .refresh),
      row.flags & 3 != 0
    {
      RefreshHost.ensure(on: self).sync(id, row: row, on: self)
    } else {
      RefreshHost.attached(to: self)?.retire(id, view: views[id])
    }
  }

  func flushPendingBeginRefreshing() {
    RefreshHost.attached(to: self)?.flushPendingBeginRefreshing()
  }

  func beginRefreshPostedTurn() -> UInt64 {
    RefreshHost.attached(to: self)?.beginPostedTurn() ?? 0
  }

  func reconcileRefresh(completedTurn: UInt64) {
    RefreshHost.attached(to: self)?.reconcilePendingPulls(completedTurn: completedTurn)
  }

  func retireRefresh(_ id: UInt32, _ view: UIView, keepingDisplay: Bool) {
    RefreshHost.attached(to: self)?.retire(id, view: view, keepingDisplay: keepingDisplay)
  }

  func resetRecycledRefresh(_ id: UInt32, _ view: UIView) {
    RefreshHost.attached(to: self)?.resetRecycled(id, view)
  }

  func detachRefreshHost() {
    RefreshHost.detach(from: self)
  }
}
