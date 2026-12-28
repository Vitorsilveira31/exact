import ExactAppModules
import ExactModules
import ShelfKit
import WidgetKit

final class ShelfModule: ExactModule {
  /// Saves the last book for the widgets, and draws the one that shows it again.
  func open(context: CallContext, args: LocalShelf_OpenArgs) async throws -> Bool {
    guard try Book(id: args.id, title: args.title).save() else { return false }
    WidgetCenter.shared.reloadTimelines(ofKind: "last-book")
    return true
  }
}
