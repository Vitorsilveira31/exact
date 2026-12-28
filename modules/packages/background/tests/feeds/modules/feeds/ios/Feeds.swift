import ExactAppModules
import ExactModules
import Foundation

/// Stands for the work that writes a widget's snapshot.
final class FeedsModule: ExactModule {
  func refresh(context _: CallContext, args _: LocalFeeds_RefreshArgs) async throws -> Bool {
    let store = UserDefaults.standard
    store.set(store.integer(forKey: "refreshes") + 1, forKey: "refreshes")
    return true
  }
}
