import CatalogKit
import ExactAppModules
import ExactModules

final class CatalogModule: ExactModule {
  func hasBook(context: CallContext, args: LocalCatalog_HasBookArgs) async throws -> Bool {
    args.id == featuredBook
  }
}
