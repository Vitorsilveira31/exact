import ExactAppModules
import ExactModules
import Foundation

final class ArticlesModule: ExactModule {
  func save(context call: CallContext, args: LocalArticles_SaveArgs) async throws -> Bool {
    UserDefaults.standard.set(args.text, forKey: args.id)
    return try await context.acknowledgeShare(args.id, for: call)
  }

  func next(context call: CallContext, args _: LocalArticles_NextArgs) async throws -> Bool {
    try await context.openNextShare(for: call)
  }
}
