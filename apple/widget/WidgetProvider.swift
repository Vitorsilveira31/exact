// What WidgetKit asks for each declared widget (LLP 1126.000 D2).
import SwiftUI
import WidgetKit

struct WidgetEntry: TimelineEntry {
  let date: Date
  let kind, app: String
  let size: CGSize
  /// Without a plan the widget shows the app's name.
  let plan: Data?
  /// One entry that the app saved, or nil for the values of `preview`.
  var props: String?
  var choices = WidgetSelection()
}

/// The App Group in which the app saves what its widgets show.
func widgetFolder() -> URL? {
  Bundle.main.bundleIdentifier.flatMap {
    FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: "group.\($0)")
  }
}

struct WidgetProvider: TimelineProvider {
  let kind: String

  private func entry(
    _ context: Context, plan: Bool, date: Date = Date(), props: String? = nil
  ) -> WidgetEntry {
    let bundle = Bundle.main
    let app = bundle.object(forInfoDictionaryKey: "CFBundleDisplayName") as? String
    let file = plan ? bundle.url(forResource: kind, withExtension: "plan") : nil
    return WidgetEntry(
      date: date, kind: kind, app: app ?? "", size: context.displaySize,
      plan: file.flatMap { try? Data(contentsOf: $0) }, props: props)
  }

  /// What the app saved (LLP 1126.000 D8), from the entry that is due now.
  func saved(_ context: Context) -> [WidgetEntry] {
    let text = try? widgetFolder().map {
      try String(contentsOf: $0.appendingPathComponent("\(kind).values"), encoding: .utf8)
    }
    let entries = (text ?? "").split(separator: "\n").compactMap { line -> WidgetEntry? in
      let parts = line.split(separator: " ", maxSplits: 1)
      guard parts.count == 2, let date = Double(parts[0]) else { return nil }
      return entry(
        context, plan: true, date: Date(timeIntervalSince1970: date / 1000),
        props: String(parts[1]))
    }
    guard let due = entries.lastIndex(where: { $0.date <= Date() }) else {
      return [entry(context, plan: false)] + entries
    }
    return Array(entries[due...])
  }

  func placeholder(in context: Context) -> WidgetEntry { entry(context, plan: true) }

  /// The gallery shows the values of `preview`. A placed widget never does.
  func snapshot(_ context: Context) -> WidgetEntry {
    context.isPreview ? entry(context, plan: true) : saved(context)[0]
  }

  func getSnapshot(in context: Context, completion: @escaping (WidgetEntry) -> Void) {
    completion(snapshot(context))
  }

  func getTimeline(in context: Context, completion: @escaping (Timeline<WidgetEntry>) -> Void) {
    completion(Timeline(entries: saved(context), policy: .never))
  }
}

extension WidgetConfiguration {
  func declared(_ title: String, _ description: String, _ families: [WidgetFamily])
    -> some WidgetConfiguration
  {
    configurationDisplayName(title).description(description).supportedFamilies(families)
      .contentMarginsDisabled()
  }
}
