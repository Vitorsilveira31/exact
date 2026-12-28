// The buttons of a Live Activity, over what it draws (LLP 1126.001 WP13).
import AppIntents
import SwiftUI

struct WidgetTarget: Sendable {
  let link: URL?
  let press: (name: String, value: String)?

  init(_ address: String?) {
    let payload = address?.unicodeScalars.dropFirst(pressPath.unicodeScalars.count)
    if address?.hasPrefix(pressPath) == true, let payload,
      let split = payload.firstIndex(of: "/")
    {
      press = (String(payload[..<split]), String(payload[split...].dropFirst()))
      link = nil
    } else {
      press = nil
      link = address.flatMap { URL(string: "exact3://" + $0) }
    }
  }
}

/// iOS performs the intent in the app, never here.
func pressActivity(_ kind: String, _ arguments: [String]) async {}

func activityButtons(_ items: [WidgetItem], _ kind: String, _ activity: String) -> some View {
  ForEach(items) { item in
    if let press = item.target.press {
      Button(
        intent: ExactActivityPress(
          kind: kind, activity: activity, name: press.name, value: press.value)
      ) { Color.clear.contentShape(Rectangle()) }
      .buttonStyle(.plain)
      .accessibilityLabel(Text(verbatim: item.name))
      .accessibilityHidden(item.hidden)
      .frame(width: item.frame.width, height: item.frame.height)
      .offset(x: item.frame.minX, y: item.frame.minY)
    }
  }
}
