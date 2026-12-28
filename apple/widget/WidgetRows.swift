// The rows of the app that the Edit Widget sheet offers (LLP 1126.000 D14).
import AppIntents

/// One row of the list that the app last saved for a kind of `intents.entities`.
private struct SavedRow: Decodable {
  let id, title: String
  let description, within: String?
}

private func saved(_ kind: String) -> [SavedRow] {
  guard let file = widgetFolder()?.appendingPathComponent("\(kind).rows"),
    let data = try? Data(contentsOf: file)
  else { return [] }
  return (try? JSONDecoder().decode([SavedRow].self, from: data)) ?? []
}

/// The build writes one type for each kind.
protocol WidgetRow: AppEntity where ID == String {
  static func kind() -> String
  /// The name of one row, which stands for a row that the list no longer has.
  static func name() -> String
  init(id: String, title: String, detail: String?)
}

extension WidgetRow {
  private init(_ row: SavedRow) {
    self.init(id: row.id, title: row.title, detail: row.description)
  }

  /// The rows within `parent`, or all without one, that hold `text`.
  static func offered(_ text: String = "", within parent: String? = nil) -> [Self] {
    let rows = saved(kind()).filter { row in
      let texts = [row.title, row.description].compactMap(\.self)
      if let parent, let within = row.within, !within.utf8.elementsEqual(parent.utf8) {
        return false
      }
      return text.isEmpty || texts.contains { $0.localizedStandardContains(text) }
    }
    return rows.map(Self.init)
  }

  /// iOS asks for a chosen row again, and forgets the choice without an answer.
  static func chosen(_ ids: [String]) -> [Self] {
    let rows = saved(kind())
    return ids.map { id in
      rows.first { $0.id.utf8.elementsEqual(id.utf8) }.map(Self.init)
        ?? Self(id: id, title: name(), detail: nil)
    }
  }

  /// The chosen `id`, or nil when the app's list has it within another parent.
  static func kept(_ id: String?, within parent: String?) -> String? {
    guard let id, let parent,
      let other = saved(kind()).first(where: { $0.id.utf8.elementsEqual(id.utf8) })?.within
    else { return id }
    return other.utf8.elementsEqual(parent.utf8) ? id : nil
  }
}

func rowTitle(_ title: String, _ detail: String?) -> DisplayRepresentation {
  DisplayRepresentation(title: "\(title)", subtitle: detail.map { "\($0)" })
}
