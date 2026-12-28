import ShelfKit
import SwiftUI
import WidgetKit

#if canImport(ExactModules) || canImport(ExactAppModules) || canImport(LocalShelf) || canImport(CatalogKit)
  #error("The widget can import an app-only module")
#endif

@main struct ShelfWidgets: WidgetBundle {
  var body: some Widget {
    LastBook()
    Streak()
  }
}

struct LastBook: Widget {
  struct Entry: TimelineEntry {
    let date: Date
    let book: Book
  }

  struct Provider: TimelineProvider {
    func placeholder(in context: Context) -> Entry { Entry(date: .now, book: Book()) }
    func getSnapshot(in context: Context, completion: @escaping (Entry) -> Void) {
      completion(Entry(date: .now, book: .last()))
    }
    func getTimeline(in context: Context, completion: @escaping (Timeline<Entry>) -> Void) {
      completion(Timeline(entries: [Entry(date: .now, book: .last())], policy: .never))
    }
  }

  var body: some WidgetConfiguration {
    StaticConfiguration(kind: "last-book", provider: Provider()) { entry in
      Text(entry.book.title).font(.headline)
        .widgetURL(entry.book.id.isEmpty ? nil : URL(string: "exact3:///books/\(entry.book.id)"))
        .containerBackground(Color("Cover"), for: .widget)
    }
    .configurationDisplayName("Last book")
    .supportedFamilies([.systemSmall])
  }
}
