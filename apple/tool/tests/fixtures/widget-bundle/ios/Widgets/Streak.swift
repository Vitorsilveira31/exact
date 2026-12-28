import SwiftUI
import WidgetKit

/// Two sample days with a reading day boundary at 4 a.m. local time.
struct Streak: Widget {
  struct Entry: TimelineEntry {
    let date: Date
    let days: Int
  }

  struct Provider: TimelineProvider {
    func placeholder(in context: Context) -> Entry { Entry(date: .now, days: 1) }
    func getSnapshot(in context: Context, completion: @escaping (Entry) -> Void) {
      completion(Entry(date: .now, days: 1))
    }
    func getTimeline(in context: Context, completion: @escaping (Timeline<Entry>) -> Void) {
      completion(Timeline(entries: entries(at: .now), policy: .never))
    }

    func entries(at now: Date) -> [Entry] {
      let four = DateComponents(hour: 4)
      let next = Calendar.current.nextDate(after: now, matching: four, matchingPolicy: .nextTime)
      return [Entry(date: now, days: 1)] + (next.map { [Entry(date: $0, days: 2)] } ?? [])
    }
  }

  var body: some WidgetConfiguration {
    StaticConfiguration(kind: "streak", provider: Provider()) { entry in
      Text("^[\(entry.days) day](inflect: true)").font(.headline)
        .widgetURL(URL(string: "exact3:///streak"))
        .containerBackground(.background, for: .widget)
    }
    .configurationDisplayName("Streak")
    .supportedFamilies([.systemSmall])
  }
}
