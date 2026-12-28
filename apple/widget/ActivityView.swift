// The Live Activities of app.json (LLP 1126.001 WP8). Each placement is as large as its content.
import ActivityKit
import SwiftUI
import WidgetKit
import os

extension ExactActivityAttributes: ActivityAttributes {}

/// What the build knows of an entry of `live_activities`.
struct DeclaredActivity: Sendable {
  let shape: String
  /// Whether a locked phone shows each placement.
  let shown: [Bool]
  let viewport: Bool
}

/// The system takes one configuration for each type of attributes. `kind` selects the plan.
struct ActivityWidget: Widget {
  var body: some WidgetConfiguration {
    ActivityConfiguration(for: ExactActivityAttributes.self) { context in
      ActivityPlacement(context: context, place: 0)
    } dynamicIsland: { context in
      DynamicIsland {
        DynamicIslandExpandedRegion(.leading) { ActivityPlacement(context: context, place: 4) }
        DynamicIslandExpandedRegion(.trailing) { ActivityPlacement(context: context, place: 5) }
        DynamicIslandExpandedRegion(.center) { ActivityPlacement(context: context, place: 6) }
        DynamicIslandExpandedRegion(.bottom) { ActivityPlacement(context: context, place: 7) }
      } compactLeading: {
        ActivityPlacement(context: context, place: 1)
      } compactTrailing: {
        ActivityPlacement(context: context, place: 2)
      } minimal: {
        ActivityPlacement(context: context, place: 3)
      }
    }
  }
}

/// One placement, by its index in the plan.
private struct ActivityPlacement: View {
  let context: ActivityViewContext<ExactActivityAttributes>
  let place: Int
  @Environment(\.dynamicTypeSize) private var textSize
  @Environment(\.colorScheme) private var scheme

  var body: some View {
    let kind = context.attributes.kind
    let declared = declaredActivities[kind]
    if let drawing = drawing(declared) {
      drawing {
        GeometryReader { geometry in
          if let items = drawing.items(geometry.size) {
            ZStack(alignment: .topLeading) {
              ForEach(items) {
                WidgetItemView(item: $0, date: drawing.date)
              }
              activityButtons(items, kind, context.activityID)
            }
            .widgetURL(items.lazy.compactMap(\.link).first)
            .activityBackgroundTint(place == 0 ? ground(items, scheme) : nil)
          } else {
            fallback
          }
        }
      }
      .padding(place == 0 ? 14 : 0)
      .privacySensitive(declared?.shown[place] != true)
    } else {
      fallback
    }
  }

  @ViewBuilder private var fallback: some View {
    if (1...3).contains(place) {
      Image(systemName: "arrow.up.forward.app")
    } else {
      Text(verbatim: name).font(.headline).padding()
    }
  }

  private var name: String {
    Bundle.main.object(forInfoDictionaryKey: "CFBundleDisplayName") as? String ?? ""
  }

  /// None for the state of another version of the app.
  private func drawing(_ declared: DeclaredActivity?) -> ActivityDrawing? {
    let activity = context.attributes.kind
    guard let declared, declared.shape == context.state.shape,
      let file = Bundle.main.url(forResource: activity, withExtension: "plan"),
      let plan = try? Data(contentsOf: file),
      let state = try? JSONEncoder().encode(context.state.state)
    else { return nil }
    return ActivityDrawing(
      plan: plan, state: String(decoding: state, as: UTF8.self), place: place,
      textSize: textSize.body, date: Date(), viewport: declared.viewport)
  }
}

/// Answers what the system offers with the size of the content, and draws in the assigned bounds.
struct ActivityDrawing: Layout {
  let plan: Data
  let state: String
  let place: Int
  let textSize: CGFloat
  let date: Date
  let viewport: Bool

  // Layout and its GeometryReader share this frame only for the lifetime of this drawing.
  private let frame = OSAllocatedUnfairLock<(CGSize, [WidgetItem]?)?>(initialState: nil)

  func items(_ offer: CGSize) -> [WidgetItem]? {
    frame.withLock { last in
      if let (size, items) = last {
        // A viewport-dependent branch may change when the system accepts our intrinsic size.
        if size == offer || (!viewport && items?.first?.frame.size == offer) { return items }
      }
      let items = render(offer)
      last = (offer, items)
      return items
    }
  }

  private func render(_ offer: CGSize) -> [WidgetItem]? {
    do {
      return try widgetFrame(
        plan: plan, props: state, size: offer, body: textSize, date: date, place: place)
    } catch {
      NSLog("activity placement %d: %@", place, String(describing: error))
      return nil
    }
  }

  private func offer(_ proposal: ProposedViewSize) -> CGSize {
    let side = { (side: CGFloat?) in side.map { $0.isFinite ? max(1, $0) : 400 } ?? 400 }
    return CGSize(width: side(proposal.width), height: side(proposal.height))
  }

  func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
    items(offer(proposal))?.first?.frame.size ?? proposal.replacingUnspecifiedDimensions()
  }

  func placeSubviews(
    in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()
  ) {
    subviews[0].place(at: bounds.origin, proposal: ProposedViewSize(bounds.size))
  }
}
