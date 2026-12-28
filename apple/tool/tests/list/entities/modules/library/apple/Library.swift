import AppIntents
import ExactAppModules

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

struct ArticleEntity: AppEntity {
  static let typeDisplayRepresentation: TypeDisplayRepresentation = "Article"
  static let defaultQuery = ArticleQuery()
  let id: String
  var displayRepresentation: DisplayRepresentation { .init(title: "\(id)") }
}

struct ArticleQuery: EntityQuery {
  func entities(for ids: [String]) async throws -> [ArticleEntity] {
    ids.map(ArticleEntity.init)
  }
}

final class LibraryModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [
      Selection.tag: Selection.factory { _, events in Selection(events: events) },
      Row.tag: Row.factory { _, events in Row(events: events) },
    ]
  }
}

private final class Selection: LocalLibrary_ArticleSelection {
  private let anchor = ExactNativeView()
  override var view: ExactNativeView { anchor }

  override func update(_ props: Props) {
    guard #available(iOS 18.4, macOS 15.4, *) else { return }
    let keys = props.keys
    anchor.appEntityUIElementProvider = { view, context in
      guard context.requests.contains(.selected) else { return [] }
      return keys.map { key in
        AppEntityUIElement(
          identifier: EntityIdentifier(for: ArticleEntity.self, identifier: key),
          bounds: view.bounds, state: .init(isSelected: true))
      }
    }
  }
}

/// Each row makes one of these and drops it when the row leaves the list.
private final class Row: LocalLibrary_ArticleRow {
  private let anchor = ExactNativeView()
  override var view: ExactNativeView { anchor }

  override func update(_ props: Props) {
    guard #available(iOS 18.4, macOS 15.4, *) else { return }
    let (article, selected) = (props.article, props.selected)
    anchor.appEntityUIElementProvider = { view, context in
      let visible = context.requests.contains { request in
        guard case .visible(let rect) = request else { return false }
        return rect.intersects(view.bounds)
      }
      guard visible else { return [] }
      return [
        AppEntityUIElement(
          identifier: EntityIdentifier(for: ArticleEntity.self, identifier: article),
          bounds: view.bounds, state: .init(isSelected: selected))
      ]
    }
  }
}
