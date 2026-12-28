import ExactAppModules
import Foundation

final class ExactPhotosModule: ExactModule {
  let directory: URL = {
    var tmp = FileManager.default.temporaryDirectory
    #if os(macOS)
      tmp.appendPathComponent(Bundle.main.bundleIdentifier ?? UUID().uuidString)
    #endif
    return tmp.appendingPathComponent("picked")
  }()
}
