import ExactAppModules
import SwiftUI
import TipKit

import struct ExactModules.CallContext

struct Lesson: Tip {
  let id: String
  var title: Text { Text("Start your collection") }
  var actions: [Action] {
    Action(id: "browse") { Text("Browse decks") }
  }
}

final class InlineTipModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [InlineTip.tag: InlineTip.factory { _, events in InlineTip(events: events) }]
  }

  required init(context: ExactModuleContext) {
    super.init(context: context)
    // TipKit shares one store across all sessions in the process.
    do {
      try Tips.configure()
    } catch {
      NSLog("Tips.configure() failed: %@", String(describing: error))
    }
  }

  func completeLesson(context: CallContext, args: LocalInlineTip_CompleteLessonArgs) async throws
    -> Bool
  {
    Lesson(id: args.lesson).invalidate(reason: .actionPerformed)
    return true
  }
}

final class InlineTip: LocalInlineTip_InlineTip {
  private let slot = TipSlot()
  private var observation: Task<Void, Never>?
  private var lesson: Lesson?
  private var lastSize = CGSize.zero
  override var view: ExactNativeView { slot }

  override func update(_ props: Props) {
    guard props.lesson != lesson?.id else { return }
    destroy()
    let tip = Lesson(id: props.lesson)
    lesson = tip
    slot.measured = { [weak self] size in
      guard let self, lastSize != size else { return }
      lastSize = size
      events.intrinsicSize(size)
    }
    observation = Task { [weak self] in
      for await status in tip.statusUpdates {
        guard !Task.isCancelled, let self else { return }
        switch status {
        case .available:
          slot.show(tip) { [weak self] in self?.browse(tip) }
        case .pending:
          slot.clear()
        case .invalidated:
          finish(browsing: false)
          return
        @unknown default: return
        }
      }
    }
  }

  func browse(_ tip: Lesson) {
    guard lesson?.id == tip.id, observation != nil, tip.shouldDisplay else { return }
    finish(browsing: true)
  }

  private func finish(browsing: Bool) {
    guard let lesson, observation != nil else { return }
    observation?.cancel()
    observation = nil
    slot.clear()
    if browsing {
      lesson.invalidate(reason: .actionPerformed)
      try? emitBrowse()
    } else {
      try? emitDismissed()
    }
  }

  override func destroy() {
    observation?.cancel()
    observation = nil
    lesson = nil
    slot.clear()
    slot.measured = nil
  }
}
