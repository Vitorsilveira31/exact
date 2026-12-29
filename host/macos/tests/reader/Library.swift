import ExactAppModules
import ExactModules
import Foundation

final class LibraryModule: ExactModule {
  /// The width of the picture names the book: 3 for `a` and 5 for `b`.
  nonisolated func illustration(context: CallContext, args: LocalLibrary_IllustrationArgs)
    async throws -> Illustration
  {
    precondition(pthread_main_np() == 0, "The reader called its provider on the main thread")
    guard args.entry == "images/map.gif", let width = ["a": 3, "b": 5][args.volume] else {
      throw URLError(.fileDoesNotExist)
    }
    var gif = [UInt8](
      Data(base64Encoded: "R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7")!)
    gif[6] = UInt8(width)
    return Illustration(type: "image/gif", body: gif)
  }
}
