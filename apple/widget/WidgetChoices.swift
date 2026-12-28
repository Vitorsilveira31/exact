// A widget whose Edit Widget sheet offers choices (LLP 1126.000 D12).
import AppIntents
import WidgetKit

protocol WidgetChoices: WidgetConfigurationIntent {
  /// Each parameter's name with the value that the person chose.
  var choices: [(String, String?)] { get }
}

/// Widget labels and values cannot contain NUL, so it separates the names and values.
struct WidgetSelection {
  let bytes: [UInt8]

  init(_ choices: [(String, String?)] = []) {
    let fields = choices.flatMap { name, value in value.map { [name, $0] } ?? [] }
    bytes = Array(fields.joined(separator: "\0").utf8)
  }

  func apply(_ session: UnsafeMutableRawPointer) -> Bool {
    bytes.isEmpty || exact_widget_choose(session, bytes, bytes.count)
  }
}

struct ChoicesProvider<Choices: WidgetChoices>: AppIntentTimelineProvider {
  let kind: String

  func placeholder(in context: Context) -> WidgetEntry {
    WidgetProvider(kind: kind).placeholder(in: context)
  }

  func snapshot(for choices: Choices, in context: Context) async -> WidgetEntry {
    var entry = WidgetProvider(kind: kind).snapshot(context)
    entry.choices = WidgetSelection(choices.choices)
    return entry
  }

  func timeline(for choices: Choices, in context: Context) async -> Timeline<WidgetEntry> {
    var entries = WidgetProvider(kind: kind).saved(context)
    let selection = WidgetSelection(choices.choices)
    for index in entries.indices { entries[index].choices = selection }
    return Timeline(entries: entries, policy: .never)
  }
}
